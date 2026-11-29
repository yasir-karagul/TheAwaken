#pragma once

#include "CoreMinimal.h"
#include "ItemInventoryFramework/InventoryLog.h"

// Doc B22 3.6 names it LogAwakenHarvest.
DECLARE_LOG_CATEGORY_EXTERN(LogAwakenHarvest, Log, All);

// Every line names the machine role (Host, Client, Offline). Use: HARVEST_LOG(Log, this, "text %d", value);
#define HARVEST_LOG(verbosity, worldContext, format, ...) \
    UE_LOG(LogAwakenHarvest, verbosity, TEXT("[%s] " format), *InventoryLog::roleName(worldContext), ##__VA_ARGS__)
