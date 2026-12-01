#include "CharacterAnimationFramework/DA_MovementTuning.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UDA_MovementTuning::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    auto require = [&context, &result](bool isSet, const TCHAR* field){
        if(!isSet){
            context.AddError(FText::FromString(FString::Printf(TEXT("%s is not set (R07 data check, Step 2)."), field)));
            result = EDataValidationResult::Invalid;
        }
    };
    require(walkSpeed > 0.0f && sprintSpeed > 0.0f && crouchSpeed > 0.0f, TEXT("walkSpeed / sprintSpeed / crouchSpeed"));
    require(movingSpeedThreshold > 0.0f, TEXT("movingSpeedThreshold"));
    require(turnInPlaceAngle > 0.0f && turnInPlaceRate > 0.0f && movingTurnRate > 0.0f, TEXT("turnInPlaceAngle / turnInPlaceRate / movingTurnRate"));
    require(ropeRideLookLimit > 0.0f, TEXT("ropeRideLookLimit"));
    require(sprintFlagGraceSeconds > 0.0f, TEXT("sprintFlagGraceSeconds"));
    require(strongCurrentSpeedFactor > 0.0f, TEXT("strongCurrentSpeedFactor"));
    require(climbReachDistance > 0.0f, TEXT("climbReachDistance"));
    require(safeFallDistance > 0.0f && safeFallSpeed > 0.0f, TEXT("safeFallDistance / safeFallSpeed"));
    require(fallDamageBySeverity.GetRichCurveConst() != nullptr && fallDamageBySeverity.GetRichCurveConst()->GetNumKeys() > 0, TEXT("fallDamageBySeverity"));
    require(!climbEndingDamageTypes.IsEmpty(), TEXT("climbEndingDamageTypes"));
    require(squeezeCapsuleHalfHeight > 0.0f && squeezeSpeed > 0.0f && squeezeTraceDistance > 0.0f, TEXT("squeezeCapsuleHalfHeight / squeezeSpeed / squeezeTraceDistance"));
    require(baseBreathSeconds > 0.0f && extendedBreathSeconds >= baseBreathSeconds && breathRefillSeconds > 0.0f, TEXT("baseBreathSeconds / extendedBreathSeconds / breathRefillSeconds"));
    require(drowningDamageAmount > 0.0f && drowningIntervalSeconds > 0.0f, TEXT("drowningDamageAmount / drowningIntervalSeconds"));
    require(!handSocketName.IsNone(), TEXT("handSocketName"));
    for(const FS_SpeedRule& rule : speedRules){
        require(rule.tag.IsValid(), TEXT("a speed rule's tag"));
    }
    return result;
}
#endif
