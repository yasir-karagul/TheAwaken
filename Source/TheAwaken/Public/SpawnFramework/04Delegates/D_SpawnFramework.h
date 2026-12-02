// Public/SpawnFramework/04Delegates/D_SpawnFramework.h
// Native multicast delegates (AddUObject): no UCLASS needed in this header.
#pragma once

#include "CoreMinimal.h"
#include "SpawnFramework/00Enums/E_SpawnFramework.h"

class ASpawnPoint;

DECLARE_MULTICAST_DELEGATE_TwoParams(FD_SpawnPointStateChanged, ASpawnPoint* /*point*/, E_SpawnPointState /*newState*/);
