// Private/SpawnFramework/USpawnSettings.cpp
#include "SpawnFramework/USpawnSettings.h"

USpawnSettings::USpawnSettings(){
    CategoryName = TEXT("Game");
    playerCountScaling = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Awaken/Spawn/DT_PlayerCountScaling.DT_PlayerCountScaling")));
}
