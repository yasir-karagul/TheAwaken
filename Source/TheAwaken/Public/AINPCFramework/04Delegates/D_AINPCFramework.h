// Public/AINPCFramework/04Delegates/D_AINPCFramework.h
// Native multicast delegates (AddUObject): no UCLASS needed in this header. Raised on the host directly and on clients from the OnRep.
#pragma once

#include "CoreMinimal.h"
#include "AINPCFramework/00Enums/E_AINPCFramework.h"

DECLARE_MULTICAST_DELEGATE_TwoParams(FD_WoundedStateChanged, E_NPCWoundedState /*previous*/, E_NPCWoundedState /*current*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FD_EnemyAwareStateChanged, E_EnemyAwareState);
DECLARE_MULTICAST_DELEGATE_OneParam(FD_SimulationTierChanged, E_SimulationTier);
DECLARE_MULTICAST_DELEGATE_OneParam(FD_BossPhaseChanged, int32 /*newPhase*/);
DECLARE_MULTICAST_DELEGATE(FD_ClearedZonesChanged);
