#include "BuildingFramework/02Tags/T_BuildingFramework.h"

UE_DEFINE_GAMEPLAY_TAG(T_Building_State_Ghost, "Building.State.Ghost");
UE_DEFINE_GAMEPLAY_TAG(T_Building_State_Placed, "Building.State.Placed");
UE_DEFINE_GAMEPLAY_TAG(T_Building_State_Strained, "Building.State.Strained");
UE_DEFINE_GAMEPLAY_TAG(T_Building_State_Collapsing, "Building.State.Collapsing");
UE_DEFINE_GAMEPLAY_TAG(T_Building_State_Collapsed, "Building.State.Collapsed");

UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_InsufficientMaterials, "Building.FailReason.InsufficientMaterials");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_NoValidSupport, "Building.FailReason.NoValidSupport");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_BlueprintLocked, "Building.FailReason.BlueprintLocked");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_Overlapping, "Building.FailReason.Overlapping");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_NoClimbSpace, "Building.FailReason.NoClimbSpace");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_TooFar, "Building.FailReason.TooFar");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_LineBlocked, "Building.FailReason.LineBlocked");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_InUse, "Building.FailReason.InUse");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_NotEmpty, "Building.FailReason.NotEmpty");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_KeepOut, "Building.FailReason.KeepOut");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_NotFound, "Building.FailReason.NotFound");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_ItemNotNeeded, "Building.FailReason.ItemNotNeeded");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_NotDamaged, "Building.FailReason.NotDamaged");
UE_DEFINE_GAMEPLAY_TAG(T_Building_FailReason_NoFuel, "Building.FailReason.NoFuel");

UE_DEFINE_GAMEPLAY_TAG(T_Building_Category_Foundation, "Building.Category.Foundation");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Category_Wall, "Building.Category.Wall");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Category_Floor, "Building.Category.Floor");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Category_Roof, "Building.Category.Roof");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Category_Door, "Building.Category.Door");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Category_Window, "Building.Category.Window");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Category_Furniture, "Building.Category.Furniture");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Category_Decoration, "Building.Category.Decoration");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Category_Traversal, "Building.Category.Traversal");

UE_DEFINE_GAMEPLAY_TAG(T_Building_Flag_PlayerBase, "Building.Flag.PlayerBase");

UE_DEFINE_GAMEPLAY_TAG(T_Building_Light_Lit, "Building.Light.Lit");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Light_Extinguished, "Building.Light.Extinguished");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Light_Fueled, "Building.Light.Fueled");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Light_Infinite, "Building.Light.Infinite");

UE_DEFINE_GAMEPLAY_TAG(T_Building_Piece_Placed, "Building.Piece.Placed");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Piece_Collapsed, "Building.Piece.Collapsed");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Piece_Destroyed, "Building.Piece.Destroyed");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Piece_DurabilityChanged, "Building.Piece.DurabilityChanged");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Placement_Rejected, "Building.Placement.Rejected");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Blueprint_StepAdvanced, "Building.Blueprint.StepAdvanced");
UE_DEFINE_GAMEPLAY_TAG(T_Building_Blueprint_Completed, "Building.Blueprint.Completed");

UE_DEFINE_GAMEPLAY_TAG(T_Building_Use_Deposit, "Building.Use.Deposit");

UE_DEFINE_GAMEPLAY_TAG(T_Interaction_Deposit, "Interaction.Deposit");   // TEMPORARY, owner B11 (BD29)
