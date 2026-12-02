#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "CharacterAnimationFramework/01Structs/S_CharacterAnimationFramework.h"

struct FRuntimeFloatCurve;

// The pure rules of R07, written once. The movement and breath components call these; the tier-1 tests call the same functions.
struct THEAWAKEN_API FCharacterAnimationMath{
    // 3.5: the product of every rule whose tag is owned, times the carry multiplier, times the strong-current factor once.
    // Order independent; 1 with no rule.
    static float speedMultiplier(float carryMultiplier, const TArray<FS_SpeedRule>& rules, const FGameplayTagContainer& ownedTags, bool isStruggling, float strongCurrentFactor);
    // 3.8 (PROPOSED severity rule): how far the distance and the speed each exceed their safe limit, the larger, as a fraction of the
    // limit. Exactly at the limit is allowed (0, Doc02 19.9).
    static float fallSeverity(const FS_FallInfo& info, float safeDistance, float safeSpeed);
    static float fallDamage(const FS_FallInfo& info, float safeDistance, float safeSpeed, const FRuntimeFloatCurve& curve);
    // 9.4: where on the route (0 = bottom, 1 = top) a point is. Recomputed from position, so a correction never leaves it wrong.
    static float routeAlpha(const FS_ClimbRoute& route, const FVector& point);
    // Step 7: the breath left at `now` (server world seconds).
    static float breathAt(const FS_BreathState& state, double now);
    // Step 7: when a draining counter reaches zero (server world seconds). Never for any other mode.
    static double breathOutTime(const FS_BreathState& state);
};
