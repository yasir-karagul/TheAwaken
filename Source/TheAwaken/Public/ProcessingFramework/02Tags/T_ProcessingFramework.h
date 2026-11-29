#pragma once

#include "NativeGameplayTags.h"

// Declared natively like every built framework. Already defined elsewhere, do not redefine: T_Station_CraftingTable and
// T_Station_Forge (R02's T_CraftingFramework, the shared Station.* namespace), T_Interaction_Machine (B11),
// T_Building_* (B01), T_Interaction_FailReason_* (B18), T_Inventory_FailReason_* (R01).

// ---- what a station satisfies (§5; sawmill and furnace: 3.4, A26-A45) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Station_HeatSource);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Station_DryingRack);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Station_SoilPlot);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Station_Sawmill);      // PROPOSED (A26-A45)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Station_Furnace);      // PROPOSED (3.4)

// ---- job state (§5) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_State_InProgress);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_State_Ready);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_State_Paused);

// ---- messages (§7) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_JobStarted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_JobReady);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_JobInterrupted);

// ---- why a job paused or stopped (the ReasonTag of JobInterrupted). PROPOSED names ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_Reason_HeatLost);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_Reason_OutputFull);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_Reason_Season);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_Reason_StationLost);

// ---- refusals (PROPOSED). Add one DT_ReasonText row per tag (Doc R10 3.9). ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_FailReason_NoRecipe);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_FailReason_RequirementNotMet);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Processing_FailReason_NothingToCollect);
