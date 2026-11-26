// Public/SurvivalTickFramework/02Tags/T_SurvivalTickFramework.h
#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// Doc B03 section 6. Survival.Meter.Illness is declared by Doc R01 (T_ItemInventoryFramework.h) and is not declared again here:
// include ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h to use T_Survival_Meter_Illness.

UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Meter_Hunger);    // Identifies the meter in broadcasts and UI bindings
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Meter_Thirst);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Meter_Fatigue);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Meter_TierChanged);    // Message. Payload FS_SurvivalTierChangedMessage. Server, then local to the owning player
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Meter_CriticalThresholdReached);    // Message. Payload FS_SurvivalCriticalMessage
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Blood_Changed);    // Message (PROPOSED). Payload FS_SurvivalBloodChangedMessage. Local to the owning player
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_IllnessSource_UntreatedWater);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_IllnessSource_SpoiledFood);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_IllnessSource_RawMeat);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_IllnessSource_Cold);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_IllnessSource_Blood);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Event_Immersion);    // Source tag of the one-shot Illness bump from freezing water (PROPOSED)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Hunger_Tier1);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Hunger_Tier2);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Hunger_Tier3);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Thirst_Tier1);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Thirst_Tier2);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Thirst_Tier3);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Fatigue_Tier1);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Fatigue_Tier2);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Illness_Tier1);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Illness_Tier2);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Illness_Tier3);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Survival_Tier_Debuff_Illness_Tier4);
