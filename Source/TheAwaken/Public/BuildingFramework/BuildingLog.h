#pragma once

#include "CoreMinimal.h"
#include "ItemInventoryFramework/InventoryLog.h"

// Doc B22 3.6 names it LogAwakenBuilding.
DECLARE_LOG_CATEGORY_EXTERN(LogAwakenBuilding, Log, All);

// Every line names the machine role (Host, Client, Offline). Use: BUILD_LOG(Log, this, "text %d", value);
#define BUILD_LOG(verbosity, worldContext, format, ...) \
    UE_LOG(LogAwakenBuilding, verbosity, TEXT("[%s] " format), *InventoryLog::roleName(worldContext), ##__VA_ARGS__)
