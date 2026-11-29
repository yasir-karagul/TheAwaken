#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// ---- Building.State.* (§7) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_State_Ghost);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_State_Placed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_State_Strained);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_State_Collapsing);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_State_Collapsed);

// ---- Building.FailReason.* (§7, 3.6, 3.13, 3.15; Tag Registry) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_InsufficientMaterials);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_NoValidSupport);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_BlueprintLocked);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_Overlapping);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_NoClimbSpace);   // PROPOSED, A117
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_TooFar);         // PROPOSED, A71
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_LineBlocked);    // PROPOSED, A71
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_InUse);          // PROPOSED, A92
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_NotEmpty);       // PROPOSED, A92
// Guide additions (Appendix B): a keep-out footprint (BD15); a request that names a piece, site or definition that does not exist;
// a blueprint deposit that fits no open slot (3.9 "the blueprint says what it needs next"); a repair of an undamaged piece.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_KeepOut);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_NotFound);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_ItemNotNeeded);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_NotDamaged);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_FailReason_NoFuel);

// ---- Building.Category.* (§7; mirrors E_BuildPieceCategory for designer-facing filtering) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Category_Foundation);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Category_Wall);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Category_Floor);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Category_Roof);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Category_Door);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Category_Window);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Category_Furniture);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Category_Decoration);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Category_Traversal);

// ---- Building.Flag.PlayerBase (§1.2; read by Doc B12) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Flag_PlayerBase);

// ---- Building.Light.* (§7, 3.7) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Light_Lit);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Light_Extinguished);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Light_Fueled);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Light_Infinite);

// ---- Messages (§11, §16 B01-05) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Piece_Placed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Piece_Collapsed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Piece_Destroyed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Piece_DurabilityChanged);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Placement_Rejected);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Blueprint_StepAdvanced);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Blueprint_Completed);

// ---- Use tags of BD12 (what holds a piece "in use"). Owners register these themselves; Building only reads them. ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Building_Use_Deposit);    // a player is depositing into a site (3.6)

// TEMPORARY here — owner Doc B11 (BD29). Remove when B11's tag file declares it, and include B11's header instead.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Interaction_Deposit);
