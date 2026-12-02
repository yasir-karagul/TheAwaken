#include "CharacterAnimationFramework/CharacterAnimationMath.h"
#include "Curves/CurveFloat.h"

float FCharacterAnimationMath::speedMultiplier(float carryMultiplier, const TArray<FS_SpeedRule>& rules, const FGameplayTagContainer& ownedTags, bool isStruggling, float strongCurrentFactor){
    float result = carryMultiplier;
    for(const FS_SpeedRule& rule : rules){
        if(rule.tag.IsValid() && ownedTags.HasTag(rule.tag)){
            result *= rule.multiplier;
        }
    }
    if(isStruggling){
        result *= strongCurrentFactor;
    }
    return FMath::Max(0.0f, result);
}

float FCharacterAnimationMath::fallSeverity(const FS_FallInfo& info, float safeDistance, float safeSpeed){
    const float byDistance = safeDistance > KINDA_SMALL_NUMBER ? (info.fallDistance - safeDistance) / safeDistance : 0.0f;
    const float bySpeed = safeSpeed > KINDA_SMALL_NUMBER ? (info.fallSpeed - safeSpeed) / safeSpeed : 0.0f;
    return FMath::Max3(0.0f, byDistance, bySpeed);
}

float FCharacterAnimationMath::fallDamage(const FS_FallInfo& info, float safeDistance, float safeSpeed, const FRuntimeFloatCurve& curve){
    const float severity = fallSeverity(info, safeDistance, safeSpeed);
    const FRichCurve* rich = curve.GetRichCurveConst();
    if(severity <= 0.0f || rich == nullptr || rich->GetNumKeys() == 0){
        return 0.0f;
    }
    return FMath::Max(0.0f, rich->Eval(severity));
}

float FCharacterAnimationMath::routeAlpha(const FS_ClimbRoute& route, const FVector& point){
    const FVector line = route.topPoint - route.bottomPoint;
    const double lengthSquared = line.SizeSquared();
    if(lengthSquared <= KINDA_SMALL_NUMBER){
        return 0.0f;
    }
    return FMath::Clamp(static_cast<float>(FVector::DotProduct(point - route.bottomPoint, line) / lengthSquared), 0.0f, 1.0f);
}

float FCharacterAnimationMath::breathAt(const FS_BreathState& state, double now){
    const float elapsed = static_cast<float>(FMath::Max(0.0, now - state.startTime));
    switch(state.mode){
        case E_BreathMode::Draining:
            return FMath::Max(0.0f, state.startValue - elapsed);
        case E_BreathMode::Refilling:
            return FMath::Min(state.capacity, state.startValue + elapsed * state.refillRate);
        default:
            return state.capacity;
    }
}

double FCharacterAnimationMath::breathOutTime(const FS_BreathState& state){
    return state.mode == E_BreathMode::Draining ? state.startTime + state.startValue : TNumericLimits<double>::Max();
}
