#pragma once

#include "CoreMinimal.h"
#include "ItemInventoryFramework/InventoryLog.h"

// Doc B22 3.6 names it LogAwakenProcessing.
DECLARE_LOG_CATEGORY_EXTERN(LogAwakenProcessing, Log, All);

// Every line names the machine role (Host, Client, Offline). Use: PROCESSING_LOG(Log, this, "text %d", value);
#define PROCESSING_LOG(verbosity, worldContext, format, ...) \
    UE_LOG(LogAwakenProcessing, verbosity, TEXT("[%s] " format), *InventoryLog::roleName(worldContext), ##__VA_ARGS__)
