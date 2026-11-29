#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// ---- Messages (§9) ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_RespawnResolved);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_VibeSequenceStarted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_DeathBagSpawned);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_PlayerRestrained);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_EscapeCompleted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_PlayerDowned);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_PlayerRevived);

// ---- Checkpoint.Vibe.* (§6). More leaves are content (DefaultGameplayTags.ini). ----
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_Vibe_Underwater);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_Vibe_EnemyBase);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_Vibe_Cave);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_Vibe_MonsterNest);

// ---- Guide additions (Appendix B, PROPOSED) ----
// The source tag of the HP changes this framework makes (Downed 0 -> 1, revive, respawn): Doc R08 sourceTag.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_Source_Downed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_Source_Revive);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_Source_Respawn);
// Refusals of the three holds.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_FailReason_NotDowned);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_FailReason_BleedOutEnded);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_FailReason_NotRestrainedHere);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_FailReason_NotOwner);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Checkpoint_FailReason_SleepSkip);
