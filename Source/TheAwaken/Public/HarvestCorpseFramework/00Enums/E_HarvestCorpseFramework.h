#pragma once

#include "CoreMinimal.h"
#include "E_HarvestCorpseFramework.generated.h"

// What a corpse is doing (B08 3.2, 3.4). Replicated; never saved (§10).
UENUM(BlueprintType)
enum class E_CorpseState : uint8{
    Lying,        // an ordinary corpse where it lies: harvestable, carryable, its lifetime runs
    Harvesting,   // a harvest hold runs on it: lifetime paused, a carry is refused (A106 S3-F18)
    Carried       // in somebody's hands (B07): lifetime paused, a harvest is refused (A93)
};

// The three states of a tree record (B08 3.6 "standing, cut with the root left, root removed").
// Standing is the default and has no record. Saved by value: never reorder, only append (Doc02 19.3).
UENUM(BlueprintType)
enum class E_TreeState : uint8{
    Standing,
    Stump,          // cut, the root is left: it regrows (3.5); stage 0 = a bare stump
    RootRemoved     // never comes back (3.5)
};

// Which of the profile's two duration/yield pairs applies (3.2).
UENUM(BlueprintType)
enum class E_HarvestToolKind : uint8{
    BareHanded,
    Tool
};
