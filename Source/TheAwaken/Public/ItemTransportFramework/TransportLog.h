#pragma once

#include "CoreMinimal.h"
#include "ItemInventoryFramework/InventoryLog.h"

// Doc B22 3.6 names it LogAwakenTransport.
DECLARE_LOG_CATEGORY_EXTERN(LogAwakenTransport, Log, All);

// Every line names the machine role (Host, Client, Offline). Use: TRANSPORT_LOG(Log, this, "text %d", value);
#define TRANSPORT_LOG(verbosity, worldContext, format, ...) \
    UE_LOG(LogAwakenTransport, verbosity, TEXT("[%s] " format), *InventoryLog::roleName(worldContext), ##__VA_ARGS__)
