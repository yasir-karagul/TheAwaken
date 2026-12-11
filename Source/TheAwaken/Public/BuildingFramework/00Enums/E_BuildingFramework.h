#pragma once

#include "CoreMinimal.h"
#include "E_BuildingFramework.generated.h"

// B01 §5. Fixed architectural classification; a new category is a code change. Mirrored by Building.Category.* tags.
UENUM(BlueprintType)
enum class E_BuildPieceCategory : uint8{
    Foundation,
    Wall,
    Floor,
    Roof,
    Door,
    Window,
    Furniture,
    Decoration,
    Traversal       // ladder and climbing rope (3.15, A117)
};

// B01 §5. Small, closed, ordinal. The falloff itself is data on the definition (3.2).
UENUM(BlueprintType)
enum class E_BuildMaterialTier : uint8{
    Wood,
    Stone,
    Metal
};

// B01 §5. Only a Ground piece can become an Anchor (3.2).
UENUM(BlueprintType)
enum class E_AttachmentMethod : uint8{
    FreeformSurface,
    Ground
};

// B01 §5, 3.2 (Strained is visual feedback only, A103 S4-F40).
UENUM(BlueprintType)
enum class E_PieceIntegrityState : uint8{
    Stable,
    Strained,
    Collapsing,
    Collapsed
};

// Guide addition: one piece or one line, placed at one or two points (3.13).
UENUM(BlueprintType)
enum class E_BuildPlacementMode : uint8{
    SinglePoint,
    TwoPoint
};

// Guide addition: why a piece left the registry. Drives the message, the refund and what happens to the contents (3.6).
UENUM(BlueprintType)
enum class E_PieceRemovalReason : uint8{
    Demolished,     // chosen by a player: refund, contents must already be empty
    Collapsed,      // lost its support: no refund, contents drop, debris hurts
    Destroyed,      // durability reached zero: no refund, contents drop (Building.Piece.Destroyed)
    Removed         // a dev command or a line whose end went away: no refund, no debris damage
};

// D7 (FIX-12): what a piece gives back when it COLLAPSES. A Destroyed piece (durability zero) is always Break.
UENUM(BlueprintType)
enum class E_CollapseOutcome : uint8{
    Break,      // nothing comes back (the B01 default)
    Recover     // its materials come back as loose items, never more than a demolish refund
};

// Doc B09 guide TR4: why a line left the registry. Passed to onLineRemoved.
UENUM(BlueprintType)
enum class E_LineRemovalCause : uint8{
    EndRemoved,     // an end piece was demolished, collapsed, destroyed or moved (3.13)
    TreeRegrowth,   // a regrown tree touches the straight line (Doc B09 3.5, Doc B08 3.5)
    Removed         // a dev command or a test
};
