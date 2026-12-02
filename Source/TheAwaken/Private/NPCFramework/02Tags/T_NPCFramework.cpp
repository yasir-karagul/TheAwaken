// Private/NPCFramework/02Tags/T_NPCFramework.cpp
#include "NPCFramework/02Tags/T_NPCFramework.h"

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_NPC_FailReason_NotEligibleToSpeak, "NPC.FailReason.NotEligibleToSpeak", "Doc R16 4: no voice tag, dead, no player near, talking, in a scene, reacting to a threat or hidden");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_NPC_FailReason_AmbientVoiceGated, "NPC.FailReason.AmbientVoiceGated", "Doc R16 3.5: another ambient bark started nearby within the gate window");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_NPC_FailReason_NoValidVoiceLine, "NPC.FailReason.NoValidVoiceLine", "Doc R16 4: Audio refused the voice line");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_NPC_FailReason_AreaLimitReached, "NPC.FailReason.AreaLimitReached", "PROPOSED (R16 guide, S5-F37): too many barks still playing in the area");
