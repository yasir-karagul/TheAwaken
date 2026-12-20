#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "UIHUDSettingsFramework/ScreenBaseWidget.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"
#include "JoinAndHostWidget.generated.h"

class UCommonButtonBase;
class UEditableText;
class UPanelWidget;
class UServerRowWidget;
class UWidget;

// UI.Screen.JoinAndHost (Step 12.2.6). GUIDE CHOICE, PROPOSED (designer, 2026-12-16, D-75): the logic is C++; the Blueprint child only
// calls it from the button clicks (small Blueprint is fine, designer 2026-12-16), and holds the Back click and the focus target. The list comes from USessionSubsystem::findOpenSessions (C++ only, so Blueprint
// could not call it). A refused join that the join-failed screen shows by itself (the version courtesy check) is not shown twice.
UCLASS(Abstract)
class THEAWAKEN_API UJoinAndHostWidget : public UScreenBaseWidget{
    GENERATED_BODY()

public:
    // The row Blueprint (WB_ServerRow, parent UServerRowWidget). Set it in Class Defaults. DEFERRED with the other Class Defaults.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="JoinAndHost")
    TSubclassOf<UServerRowWidget> rowClass;

    // Asks the transport for the open rooms and rebuilds the list. Called when the screen opens.
    UFUNCTION(BlueprintCallable, Category="JoinAndHost")
    void refreshServers();

    // Event Construct calls this once, with the six Designer widgets (Is Variable on). Without it the screen has nothing to show.
    UFUNCTION(BlueprintCallable, Category="JoinAndHost")
    void registerWidgets(UPanelWidget* serversList, UEditableText* inviteLink, UWidget* passwordPanel, UEditableText* passwordText, UCommonButtonBase* joinServerBtn, UCommonButtonBase* joinLinkBtn);

    // The four button clicks. The Blueprint (OnButtonBaseClicked of the button) calls them. UCommonButtonBase::OnButtonBaseClicked
    // is protected in 5.8, so C++ cannot bind it from here.
    UFUNCTION(BlueprintCallable, Category="JoinAndHost")
    void joinSelected();

    UFUNCTION(BlueprintCallable, Category="JoinAndHost")
    void joinFromLink();

    UFUNCTION(BlueprintCallable, Category="JoinAndHost")
    void confirmPassword();

    UFUNCTION(BlueprintCallable, Category="JoinAndHost")
    void cancelPassword();

    // The first row of the list, or null: for GetDesiredFocusTarget.
    UFUNCTION(BlueprintPure, Category="JoinAndHost")
    UWidget* getFirstRow() const;

protected:
    virtual void NativeOnActivated() override;
    virtual void NativeDestruct() override;

    // The widgets are ordinary Blueprint variables (designer, 2026-12-16: they must be visible in the Blueprint). The Blueprint hands
    // them over once in registerWidgets (Event Construct). The names differ from the Designer names on purpose: the same name in the
    // parent class would clash with the Blueprint variable.
    UPROPERTY(Transient)
    TObjectPtr<UPanelWidget> serversBox;

    UPROPERTY(Transient)
    TObjectPtr<UEditableText> inviteLinkField;

    UPROPERTY(Transient)
    TObjectPtr<UWidget> passwordOverlay;

    UPROPERTY(Transient)
    TObjectPtr<UEditableText> passwordField;

    UPROPERTY(Transient)
    TObjectPtr<UCommonButtonBase> joinServerButton;

    UPROPERTY(Transient)
    TObjectPtr<UCommonButtonBase> joinLinkButton;

private:
    UFUNCTION()
    void onRowPicked(int32 rowIndex);

    void showRooms(const TArray<FS_RoomInfo>& found);
    void joinRoom(const FS_RoomInfo& room, const FString& password);
    void showPassword();
    void hidePassword();
    void setJoining(bool joining);
    // After an accepted join the host may not have started yet: the guest waits in the room. This opens the server lobby screen then (D-79).
    void startWatchingForLobby();
    void stopWatchingForLobby();
    bool tickWatch(float deltaTime);
    void updateButtons();
    void showFailure(const FGameplayTag& reasonTag) const;

    TArray<FS_RoomInfo> rooms;
    int32 selectedIndex = INDEX_NONE;
    // True from a join call that was accepted for processing until the screen is activated again (a refusal opens the
    // join-failed screen over this one; closing it activates this screen again).
    bool isJoining = false;
    // Counts the refreshes: a late answer of an older findOpenSessions is dropped.
    int32 refreshToken = 0;
    FTSTicker::FDelegateHandle watchHandle;
};
