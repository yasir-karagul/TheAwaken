#pragma once

#include "CoreMinimal.h"
#include "HarvestCorpseFramework/01Structs/S_HarvestCorpseFramework.h"

// The pure rules of B08. No UObject, no world: every function is unit-tested (HV3.3).
struct THEAWAKEN_API FHarvestMath{
    // 3.2 (A93 UD12, A98): quantity x multiplier, halves round up, never less than 1 when the harvest succeeds.
    static int32 scaleQuantity(int32 quantity, float multiplier);

    // 3.1, 3.2, HD9: the stacks a harvest grants, in table order. carriedWeaponItemId is added once, quantity 1, unmultiplied.
    static void buildYield(const TArray<FS_HarvestYieldEntry>& entries, float multiplier, bool includesCarriedWeapon, FName carriedWeaponItemId, TArray<FS_ItemStack>& outStacks);

    // A102 ST-12 (Doc02 19.3 kind 3): an id from the tree type and the position rounded to a fixed grid. Deterministic on every
    // machine and in every run; independent of the streaming cell size.
    static FGuid makeTreeId(FName treeTypeId, const FVector& location, float gridCm);

    // HD20: the stage reached after countedDays of a regrowDays regrowth with stageCount stages. 0 = stump; stageCount = standing.
    // Stage k is reached once countedDays >= ceil(k * regrowDays / stageCount).
    static int32 stageForCountedDays(int64 countedDays, int32 regrowDays, int32 stageCount);

    // HD20, HD21 (3.5, A93 EX6): whole in-game days elapsed from the saved cut time to evaluationGameTime, minus the postponed days.
    static int64 countedDays(const FS_TreeRecord& record, int64 evaluationGameTime);

    // R12's fixed day length in game seconds (UTimeMathLibrary::secondsPerDay). Repeated here so this file needs no world.
    static constexpr int64 gameSecondsPerDay = 86400;

    // A106 S3-F20: rolled once, at the cut. Inclusive on both ends.
    static int32 rollRegrowDays(int32 minDays, int32 maxDays, FRandomStream& stream);
};
