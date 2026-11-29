#pragma once

#include "CoreMinimal.h"
#include "ItemInventoryFramework/InventoryLog.h"

// Doc B22 3.6 names it LogAwakenCheckpoint.
DECLARE_LOG_CATEGORY_EXTERN(LogAwakenCheckpoint, Log, All);

#define CHECKPOINT_LOG(verbosity, worldContext, format, ...) \
    UE_LOG(LogAwakenCheckpoint, verbosity, TEXT("[%s] " format), *InventoryLog::roleName(worldContext), ##__VA_ARGS__)
