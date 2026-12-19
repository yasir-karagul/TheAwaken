#include "UIHUDSettingsFramework/ServerRowWidget.h"

void UServerRowWidget::setRoom(const FS_RoomInfo& room, int32 index){
    rowIndex = index;
    // The host's platform name is data, not a text key. The numbers need no localisation.
    onRoomSet(FText::FromString(room.hostDisplayName),
        FText::FromString(FString::Printf(TEXT("%d / %d"), room.playerCount, room.maxPlayers)),
        room.hasPassword);
}

void UServerRowWidget::notifyPicked(){
    onPicked.Broadcast(rowIndex);
}
