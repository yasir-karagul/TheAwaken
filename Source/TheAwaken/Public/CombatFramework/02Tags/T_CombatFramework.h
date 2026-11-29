#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// ---- Messages (Doc R03 section 7). Tag strings are Domain.Noun.Verb; only the C++ variable takes the T_ form (Doc02 20.2) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_DamageApplied);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_HPDepleted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_Death);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_BloodSplashed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_WeaponBroke);

// ---- Refusal reasons (Doc02 6). The first five are in the Tag Registry (A75); the last four are NEW and PROPOSED ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_FailReason_CarryActive);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_FailReason_OutOfRange);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_FailReason_NoLineOfSight);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_FailReason_NotReady);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_FailReason_NotLoaded);
// PROPOSED: a command was called on a client.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_FailReason_NotServer);
// PROPOSED: the attacker is Incapacitated, in a dialogue, mid-dodge, holding Block or dead (R03 3.6).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_FailReason_NotAllowed);
// PROPOSED: damage refused at step 1 of the order (R03 3.7).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_FailReason_TargetProtected);
// PROPOSED: a malformed request (no victim, no damage type, a zero aim direction).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Combat_FailReason_InvalidRequest);

// ---- The one damage vocabulary (Doc R03 3.9) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Melee);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Projectile);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Explosion);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Drowning);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Burning);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Poison);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Starvation);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Dehydration);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Illness);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Fall);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_DamageType_Debris);

// ---- PROPOSED (Doc R03 3.4a): the name of the firearm entry in Doc B12's data list of player noises ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Noise_Firearm);

namespace CombatTags{
    // Every DamageType.* tag above. The data check compares DT_DamageTypes against this list.
    THEAWAKEN_API const TArray<FGameplayTag>& getDamageTypeTags();
}
