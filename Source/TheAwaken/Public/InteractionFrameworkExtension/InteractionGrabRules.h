// Public/InteractionFrameworkExtension/InteractionGrabRules.h
// PROPOSED (Doc B11 guide Step 6). The pure part of grab validation: no world, no actors. Follows the pattern of FInteractionRules:
// the component calls it at runtime and the automation test calls the same functions.
#pragma once

#include "CoreMinimal.h"

struct THEAWAKEN_API FInteractionGrabRules{
    // Doc02 19.6: a target must lie within maxReach of the host's eye. Beyond it the point is pulled back onto that distance.
    static FVector clampToReach(const FVector& eye, const FVector& point, float maxReach);

    // The target may move at most maxStep per update (maxGrabSpeed times the time since the last update): a client cannot teleport furniture. Step 9.3 applies it to the offset from the host's eye, so it limits how fast the held object moves relative to the player.
    static FVector limitStep(const FVector& from, const FVector& to, float maxStep);
};
