#include "CombatFramework/DA_HitZoneMultipliers.h"
#include "Components/SkeletalMeshComponent.h"

UDA_HitZoneMultipliers::UDA_HitZoneMultipliers(){
    multipliers.Add(E_HitZone::Head, 2.0f);
    multipliers.Add(E_HitZone::Arm, 0.75f);
    multipliers.Add(E_HitZone::Torso, 1.0f);
    multipliers.Add(E_HitZone::Leg, 1.0f);

    for(const TCHAR* bone : {TEXT("head"), TEXT("neck_01"), TEXT("neck_02")}){
        fallbackBoneZones.Add(FName(bone), E_HitZone::Head);
    }
    // Only the main bones are listed. Fingers, twist and corrective bones are not: they reach their zone through the parent walk in getZoneForBone.
    // The IK bones sit at the hands and feet in the reference pose but hang off the skeleton root, so the walk cannot reach them and they are listed.
    for(const TCHAR* bone : {TEXT("upperarm_l"), TEXT("upperarm_r"), TEXT("lowerarm_l"), TEXT("lowerarm_r"), TEXT("hand_l"), TEXT("hand_r"), TEXT("ik_hand_l"), TEXT("ik_hand_r")}){
        fallbackBoneZones.Add(FName(bone), E_HitZone::Arm);
    }
    for(const TCHAR* bone : {TEXT("thigh_l"), TEXT("thigh_r"), TEXT("calf_l"), TEXT("calf_r"), TEXT("foot_l"), TEXT("foot_r"), TEXT("ball_l"), TEXT("ball_r"), TEXT("ik_foot_l"), TEXT("ik_foot_r")}){
        fallbackBoneZones.Add(FName(bone), E_HitZone::Leg);
    }
}

float UDA_HitZoneMultipliers::getMultiplier(E_HitZone zone) const{
    const float* found = multipliers.Find(zone);
    return found != nullptr ? *found : 1.0f;
}

E_HitZone UDA_HitZoneMultipliers::getZoneForBone(FName bone, const USkeletalMeshComponent* mesh) const{
    // Walk up the skeleton until a bone with an entry is found. The cap stops a malformed skeleton from looping.
    FName current = bone;
    for(int32 depth = 0; depth < 32 && !current.IsNone(); depth++){
        const E_HitZone* found = fallbackBoneZones.Find(current);
        if(found != nullptr){
            return *found;
        }
        current = mesh != nullptr ? mesh->GetParentBone(current) : FName();
    }
    return E_HitZone::Torso;
}

#if WITH_EDITOR
#include "Misc/DataValidation.h"

// R03 3.13: one row per zone, no negative multiplier.
EDataValidationResult UDA_HitZoneMultipliers::IsDataValid(FDataValidationContext& context) const{
    EDataValidationResult result = Super::IsDataValid(context);
    for(E_HitZone zone : {E_HitZone::Head, E_HitZone::Torso, E_HitZone::Arm, E_HitZone::Leg}){
        const float* found = multipliers.Find(zone);
        if(found == nullptr){
            context.AddError(FText::FromString(TEXT("multipliers has no row for one of the four zones")));
            result = EDataValidationResult::Invalid;
        }else if(*found < 0.0f){
            context.AddError(FText::FromString(TEXT("a zone multiplier cannot be negative")));
            result = EDataValidationResult::Invalid;
        }
    }
    return result;
}
#endif
