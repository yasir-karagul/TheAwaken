// Public/DialogueFramework/02Tags/T_DialogueFramework.h
// Doc R11 section 5. Tag strings stay Domain.Noun.Verb; only the C++ variable takes the T_ form (Doc02 20.2).
// The four refusal reasons of a Talk (HostOnly, Busy, EnemyAware, Cooldown) are declared in T_InteractionCoreFramework.h. Do not redeclare them.
#pragma once

#include "NativeGameplayTags.h"

// State. Set on the player while a conversation is open. Combat, Stats, Ability, Cinematic and the Class Table read it already.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_State_Active);

// Messages
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_NodeReached);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_Completed);

// End causes (R11 3.6)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_EndReason_Completed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_EndReason_ClosedByPlayer);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_EndReason_Idle);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_EndReason_PlayerLeft);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_EndReason_NPCDied);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_EndReason_FailedStep);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_EndReason_SessionEnded);
// PROPOSED names (Index A108, S6-F07 and S6-F09)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_EndReason_TimedOut);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dialogue_EndReason_SceneTookNPC);
