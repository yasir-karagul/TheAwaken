#include "HarvestCorpseFramework/HarvestMath.h"
#include "Misc/Crc.h"

int32 FHarvestMath::scaleQuantity(int32 quantity, float multiplier){
    if(quantity <= 0){
        return 0;
    }
    // floor(x + 0.5) rounds halves up (A98). The epsilon keeps 2 x 0.25 = 0.5 from landing at 0.49999 in float.
    const double scaled = static_cast<double>(quantity) * static_cast<double>(FMath::Max(multiplier, 0.0f));
    const int32 rounded = FMath::FloorToInt32(scaled + 0.5 + 1.0e-6);
    return FMath::Max(1, rounded);
}

void FHarvestMath::buildYield(const TArray<FS_HarvestYieldEntry>& entries, float multiplier, bool includesCarriedWeapon, FName carriedWeaponItemId, TArray<FS_ItemStack>& outStacks){
    outStacks.Reset();
    for(const FS_HarvestYieldEntry& entry : entries){
        if(entry.itemId.IsNone()){
            continue;
        }
        FS_ItemStack stack;
        stack.itemId = entry.itemId;
        stack.quantity = scaleQuantity(entry.quantity, multiplier);
        outStacks.Add(stack);
    }
    if(includesCarriedWeapon && !carriedWeaponItemId.IsNone()){
        FS_ItemStack weapon;
        weapon.itemId = carriedWeaponItemId;
        weapon.quantity = 1;
        outStacks.Add(weapon);
    }
}

FGuid FHarvestMath::makeTreeId(FName treeTypeId, const FVector& location, float gridCm){
    const double grid = FMath::Max(static_cast<double>(gridCm), 1.0);
    const int32 cellX = FMath::RoundToInt32(location.X / grid);
    const int32 cellY = FMath::RoundToInt32(location.Y / grid);
    const int32 cellZ = FMath::RoundToInt32(location.Z / grid);
    // StrCrc32 of the lower-case string is stable across runs and machines (an FName's hash is not).
    const uint32 typeHash = FCrc::StrCrc32(*treeTypeId.ToString().ToLower());
    return FGuid(typeHash, static_cast<uint32>(cellX), static_cast<uint32>(cellY), static_cast<uint32>(cellZ));
}

int32 FHarvestMath::stageForCountedDays(int64 countedDays, int32 regrowDays, int32 stageCount){
    if(stageCount <= 0){
        return 0;
    }
    if(regrowDays <= 0){
        return stageCount;
    }
    if(countedDays <= 0){
        return 0;
    }
    // floor(days * N / R) >= k  <=>  days >= ceil(k * R / N).
    const int64 stage = (countedDays * static_cast<int64>(stageCount)) / static_cast<int64>(regrowDays);
    return static_cast<int32>(FMath::Clamp<int64>(stage, 0, stageCount));
}

int64 FHarvestMath::countedDays(const FS_TreeRecord& record, int64 evaluationGameTime){
    const int64 elapsed = evaluationGameTime - record.cutGameTime;
    if(elapsed <= 0){
        return 0;
    }
    return FMath::Max<int64>(0, elapsed / gameSecondsPerDay - record.postponedDays);
}

int32 FHarvestMath::rollRegrowDays(int32 minDays, int32 maxDays, FRandomStream& stream){
    const int32 low = FMath::Max(1, FMath::Min(minDays, maxDays));
    const int32 high = FMath::Max(low, maxDays);
    return stream.RandRange(low, high);
}
