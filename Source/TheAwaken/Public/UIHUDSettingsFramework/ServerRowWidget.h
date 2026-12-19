#pragma once

#include "CoreMinimal.h"
#include "CommonButtonBase.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"
#include "ServerRowWidget.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_ServerRowPicked, int32, rowIndex);

// One entry of the server list of UI.Screen.JoinAndHost (Step 12.2.6). GUIDE CHOICE, PROPOSED (designer, 2026-12-16):
// the row is a C++ child of UCommonButtonBase; WB_ServerRow is reparented to it. It shows the room and tells the screen when
// notifyPicked is called (one Blueprint node). Selection (the highlighted state) is the button's own Selectable state, set by the screen.
UCLASS(Abstract)
class THEAWAKEN_API UServerRowWidget : public UCommonButtonBase{
    GENERATED_BODY()

public:
    // Raised when the row is clicked, with the index given to setRoom.
    UPROPERTY(BlueprintAssignable, Category="ServerRow")
    FD_ServerRowPicked onPicked;

    // Called by the screen. It remembers the index and calls onRoomSet with the texts to show.
    UFUNCTION(BlueprintCallable, Category="ServerRow")
    void setRoom(const FS_RoomInfo& room, int32 index);

    // The Blueprint (WB_ServerRow) implements it with three nodes: Txt_HostName.SetText(hostName), Txt_PlayerCount.SetText(playerCount),
    // Img_Lock visible only when hasPassword. The widgets stay ordinary Blueprint variables (designer, 2026-12-16).
    UFUNCTION(BlueprintImplementableEvent, Category="ServerRow")
    void onRoomSet(const FText& hostName, const FText& playerCount, bool hasPassword);

    UFUNCTION(BlueprintPure, Category="ServerRow")
    int32 getRowIndex() const{ return rowIndex; }

    // The Blueprint (WB_ServerRow, event OnButtonBaseClicked) calls this: it raises onPicked. The click delegate of
    // UCommonButtonBase is protected in 5.8, so the row cannot listen to itself from outside the Blueprint.
    UFUNCTION(BlueprintCallable, Category="ServerRow")
    void notifyPicked();

private:
    int32 rowIndex = INDEX_NONE;
};
