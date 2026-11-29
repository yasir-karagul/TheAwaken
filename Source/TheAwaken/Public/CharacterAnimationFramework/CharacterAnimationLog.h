#pragma once

#include "CoreMinimal.h"
#include "ItemInventoryFramework/InventoryLog.h"

// Doc B22 3.6.
DECLARE_LOG_CATEGORY_EXTERN(LogAwakenCharacter, Log, All);

// Every line names the machine role (Host, Client, Offline). Use: CHARACTER_LOG(Log, this, "text %d", value);
#define CHARACTER_LOG(verbosity, worldContext, format, ...) \
    UE_LOG(LogAwakenCharacter, verbosity, TEXT("[%s] " format), *InventoryLog::roleName(worldContext), ##__VA_ARGS__)
