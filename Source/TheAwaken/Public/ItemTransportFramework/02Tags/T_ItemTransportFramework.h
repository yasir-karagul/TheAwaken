#pragma once

#include "NativeGameplayTags.h"

// Declared natively like every built framework; the project has no DefaultGameplayTags.ini entries for these.
// Already defined elsewhere, do not redefine: T_Interaction_Rope (B11 header), T_Cosmetic_Event_Building_PacketSent (B21),
// T_Interaction_FailReason_* (B18), T_Inventory_FailReason_* (R01).

// ---- messages (§7) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_PacketSent);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_PacketArrived);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_RideStarted);    // approved, A101
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_RideEnded);      // approved, A101

// ---- states (§5, TD24) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_State_Idle);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_State_InTransit);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_State_Riding);   // PROPOSED name (A101 note)

// ---- refusals (§5, approved A104). Add one DT_ReasonText row per tag (Doc R10 3.9). ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_FailReason_DestinationFull);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_FailReason_CapReached);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Transport_FailReason_WrongWay);
