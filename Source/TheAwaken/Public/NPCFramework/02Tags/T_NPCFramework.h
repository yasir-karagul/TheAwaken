// Public/NPCFramework/02Tags/T_NPCFramework.h
// Doc R16 §4 and the R16 guide Step 2. No NPC.Behavior.* (problem 20: behavior is B12's). Interaction.Talk is B11's
// (T_InteractionFrameworkExtension.h, problem 6): include that header, never redeclare it here.
#pragma once

#include "NativeGameplayTags.h"

// Gating is an expected outcome, not an error (§4): logged at Verbose.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_NPC_FailReason_NotEligibleToSpeak);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_NPC_FailReason_AmbientVoiceGated);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_NPC_FailReason_NoValidVoiceLine);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_NPC_FailReason_AreaLimitReached);   // PROPOSED (guide, S5-F37)
