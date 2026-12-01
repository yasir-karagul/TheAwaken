// Public/AINPCFramework/AINPCLog.h
#pragma once

#include "CoreMinimal.h"
#include "ItemInventoryFramework/InventoryLog.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenAI, Log, All);   // Doc B22 3.6

// Every line names the machine role (Host, Client, Offline). Use: AI_LOG(Log, this, "text %d", value);
#define AI_LOG(verbosity, worldContext, format, ...) \
    UE_LOG(LogAwakenAI, verbosity, TEXT("[%s] " format), *InventoryLog::roleName(worldContext), ##__VA_ARGS__)
