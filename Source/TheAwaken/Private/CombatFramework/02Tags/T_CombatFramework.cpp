#include "CombatFramework/02Tags/T_CombatFramework.h"

UE_DEFINE_GAMEPLAY_TAG(T_Combat_DamageApplied, "Combat.DamageApplied");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_HPDepleted, "Combat.HPDepleted");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_Death, "Combat.Death");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_BloodSplashed, "Combat.BloodSplashed");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_WeaponBroke, "Combat.WeaponBroke");

UE_DEFINE_GAMEPLAY_TAG(T_Combat_FailReason_CarryActive, "Combat.FailReason.CarryActive");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_FailReason_OutOfRange, "Combat.FailReason.OutOfRange");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_FailReason_NoLineOfSight, "Combat.FailReason.NoLineOfSight");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_FailReason_NotReady, "Combat.FailReason.NotReady");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_FailReason_NotLoaded, "Combat.FailReason.NotLoaded");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_FailReason_NotServer, "Combat.FailReason.NotServer");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_FailReason_NotAllowed, "Combat.FailReason.NotAllowed");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_FailReason_TargetProtected, "Combat.FailReason.TargetProtected");
UE_DEFINE_GAMEPLAY_TAG(T_Combat_FailReason_InvalidRequest, "Combat.FailReason.InvalidRequest");

UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Melee, "DamageType.Melee");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Projectile, "DamageType.Projectile");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Explosion, "DamageType.Explosion");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Drowning, "DamageType.Drowning");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Burning, "DamageType.Burning");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Poison, "DamageType.Poison");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Starvation, "DamageType.Starvation");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Dehydration, "DamageType.Dehydration");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Illness, "DamageType.Illness");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Fall, "DamageType.Fall");
UE_DEFINE_GAMEPLAY_TAG(T_DamageType_Debris, "DamageType.Debris");

UE_DEFINE_GAMEPLAY_TAG(T_Noise_Firearm, "Noise.Firearm");

namespace CombatTags{

    // Built on first use, because a native tag has no value before the tag manager has finished adding native tags.
    const TArray<FGameplayTag>& getDamageTypeTags(){
        static TArray<FGameplayTag> tags;
        if(tags.Num() == 0){
            tags.Add(T_DamageType_Melee.GetTag());
            tags.Add(T_DamageType_Projectile.GetTag());
            tags.Add(T_DamageType_Explosion.GetTag());
            tags.Add(T_DamageType_Drowning.GetTag());
            tags.Add(T_DamageType_Burning.GetTag());
            tags.Add(T_DamageType_Poison.GetTag());
            tags.Add(T_DamageType_Starvation.GetTag());
            tags.Add(T_DamageType_Dehydration.GetTag());
            tags.Add(T_DamageType_Illness.GetTag());
            tags.Add(T_DamageType_Fall.GetTag());
            tags.Add(T_DamageType_Debris.GetTag());
        }
        return tags;
    }
}
