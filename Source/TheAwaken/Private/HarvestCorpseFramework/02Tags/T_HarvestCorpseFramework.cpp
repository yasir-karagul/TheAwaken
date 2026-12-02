#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_Archetype, "Harvest.Archetype", "Root. Which DA_HarvestProfile a corpse uses (Doc B08 5)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_Archetype_Human, "Harvest.Archetype.Human", "Human corpses (Doc B08 5)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_Archetype_Human_Bandit, "Harvest.Archetype.Human.Bandit", "Bandit: weapon + cloth (Doc B08 3.1)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_Archetype_Animal, "Harvest.Archetype.Animal", "Animal corpses (Doc B08 5)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_Archetype_Animal_Deer, "Harvest.Archetype.Animal.Deer", "Deer: meat + hide (Doc B08 3.1)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_Archetype_Monster, "Harvest.Archetype.Monster", "Monster corpses (Doc B08 5)");

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_CorpseSpawned, "Harvest.CorpseSpawned", "Server only, and local on every machine from the corpse's replicated archetype. VFX, Audio");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_Completed, "Harvest.Completed", "Server, then local to the owning player. UI item popup, Inventory");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_Tree_Changed, "Harvest.Tree.Changed", "PROPOSED. Local on every machine, from the cut-tree carrier. Audio, VFX");

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_FailReason_Carried, "Harvest.FailReason.Carried", "The corpse is being carried (Doc B08 3.2, A93)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_FailReason_BeingHarvested, "Harvest.FailReason.BeingHarvested", "A harvest hold runs on this corpse (Doc B08 3.4)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Harvest_FailReason_NeedsTool, "Harvest.FailReason.NeedsTool", "PROPOSED. Removing a root needs a tool (HD19)");

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Interaction_Harvest, "Interaction.Harvest", "Hold. In-place harvest of a corpse (Doc B08 3.2, Doc B11 3.4)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Interaction_RemoveRoot, "Interaction.RemoveRoot", "PROPOSED. Hold. Remove a stump's root (Doc B08 3.5)");
