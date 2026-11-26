#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// Source tags (Doc R15 3.2). Nine, all kept.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_Source_Combat);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_Source_Ability);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_Source_Animation);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_Source_Building);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_Source_Items);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_Source_AI);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_Source_Checkpoint);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_Source_Weather);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_Source_World);

// Fail reasons (Doc R15 section 4).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_FailReason_UnregisteredEffectTag);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_FailReason_NiagaraSystemUnresolved);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_VFX_FailReason_EffectBudgetExceeded);
