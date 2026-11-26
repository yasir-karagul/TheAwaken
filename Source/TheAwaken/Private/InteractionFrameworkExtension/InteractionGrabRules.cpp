// Private/InteractionFrameworkExtension/InteractionGrabRules.cpp
#include "InteractionFrameworkExtension/InteractionGrabRules.h"

FVector FInteractionGrabRules::clampToReach(const FVector& eye, const FVector& point, float maxReach){
    const FVector offset = point - eye;
    const float length = static_cast<float>(offset.Size());
    if(length <= maxReach || length <= UE_KINDA_SMALL_NUMBER){
        return point;
    }
    return eye + offset * (maxReach / length);
}

FVector FInteractionGrabRules::limitStep(const FVector& from, const FVector& to, float maxStep){
    const FVector delta = to - from;
    const float length = static_cast<float>(delta.Size());
    if(length <= maxStep || length <= UE_KINDA_SMALL_NUMBER){
        return to;
    }
    return from + delta * (maxStep / length);
}
