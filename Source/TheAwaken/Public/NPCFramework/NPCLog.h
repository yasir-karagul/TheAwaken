// Public/NPCFramework/NPCLog.h
// Doc R16 guide Step 1 item 4 (Doc B22 3.6): LogAwakenNPC. Every line names the machine role (Host, Client, Offline), like CarryLog.h.
#pragma once

#include "CoreMinimal.h"
#include "ItemInventoryFramework/InventoryLog.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenNPC, Log, All);

// Use: NPC_LOG(Log, this, "text %d", value);
#define NPC_LOG(verbosity, worldContext, format, ...) \
    UE_LOG(LogAwakenNPC, verbosity, TEXT("[%s] " format), *InventoryLog::roleName(worldContext), ##__VA_ARGS__)
