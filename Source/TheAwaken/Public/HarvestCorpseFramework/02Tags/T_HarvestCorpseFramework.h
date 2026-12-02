#pragma once

#include "NativeGameplayTags.h"

// B08 §5. Which DA_HarvestProfile a dying enemy's corpse uses. The leaves are content: add one per family as profiles are made
// (Doc02 19.8 rule 1). The code only ever uses the root, for the editor filter and the parent walk of HD6.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_Archetype);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_Archetype_Human);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_Archetype_Human_Bandit);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_Archetype_Animal);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_Archetype_Animal_Deer);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_Archetype_Monster);

// Messages (B08 §8, HD12)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_CorpseSpawned);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_Completed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_Tree_Changed);          // PROPOSED (HD12)

// Refusal reasons (Doc02 §6, HD19, HD25). Add one DT_ReasonText row per tag (Doc R10 3.9, HV11.5).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_FailReason_Carried);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_FailReason_BeingHarvested);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Harvest_FailReason_NeedsTool);

// Interaction type tags owned by this framework (B18 §5: each owner names its interactables). Doc B11 declares the others.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Interaction_Harvest);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Interaction_RemoveRoot);       // PROPOSED (HD19)
