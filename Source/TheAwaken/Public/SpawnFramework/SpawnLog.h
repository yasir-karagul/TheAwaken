// Public/SpawnFramework/SpawnLog.h
#pragma once

#include "CoreMinimal.h"
#include "ItemInventoryFramework/InventoryLog.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenSpawn, Log, All);   // Doc B22 3.6

// Every line names the machine role (Host, Client, Offline). Use: SPAWN_LOG(Log, this, "text %d", value);
#define SPAWN_LOG(verbosity, worldContext, format, ...) \
    UE_LOG(LogAwakenSpawn, verbosity, TEXT("[%s] " format), *InventoryLog::roleName(worldContext), ##__VA_ARGS__)
