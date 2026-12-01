// Public/AINPCFramework/02Tags/T_AINPCFramework.h
// Doc B12 Step 2. B12 owns AI.*, Perception.Sense.*, the Noise.* leaves (not Noise.Firearm, R03) and Faction.Player.
// Not declared here (owners' headers): Noise.Firearm (T_CombatFramework), Cosmetic.Event.AI.* (T_CosmeticEventsEnvironmentPresentationFramework),
// Interaction.FailReason.EnemyAware / Busy / NotAllowedInState (T_InteractionCoreFramework).
#pragma once

#include "NativeGameplayTags.h"

// Capabilities (3.1): held as a tag container on the profile
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Capability_CanSee);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Capability_CanHear);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Capability_CanSmell);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Capability_CanUseWeapons);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Capability_CanDodge);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Capability_CanBlock);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Capability_CanRetreat);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Capability_CanCarryWounded);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Capability_CanLead);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Capability_CanIssueCommands);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Capability_CanUseCover);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Capability_CanRecover);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Capability_CanBreach);

// Duties (3.10). AI.Duty.Current is the linked-asset state tag of the root tree (problem 34)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Duty_GatherWood);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Duty_GuardBase);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Duty_FollowPlayer);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Duty_Patrol);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Duty_Standby);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Duty_Current);

// Group commands (3.6, 3.15)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Command_Attack);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Command_Defend);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Command_Retreat);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Command_Follow);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Command_ProtectLeader);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Command_ProtectLocation);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Command_Regroup);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Command_Received);

// States (section 6), mirrored on the pawn's ASC as replicated loose tags (TagOnly)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_State_Fleeing);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_State_Warning);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_State_Defending);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_State_Wounded);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_State_Retreating);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_State_Hiding);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_State_Frozen);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_State_Suspended);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_State_Frozen_Scene);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_State_Frozen_Carried);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_State_Frozen_Phase);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_State_Frozen_Unattended);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_State_Frozen_SleepSkip);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_State_Frozen_Dev);

// Memory record types (3.3)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Memory_Enemy);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Memory_Noise);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Memory_Body);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Memory_WoundedAlly);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Memory_Structure);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Memory_Resource);

// Threat situations: the rows of the 3.11 table (Step 12)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Situation_AwayOnDuty);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Situation_FollowingPlayer);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Situation_OnStandby);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Situation_InsideBase);

// Group roles (3.6)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Role_Leader);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Role_Commander);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Role_Combat);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Role_Support);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Role_Scout);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Role_Worker);

// Fear sources that have no other tag (3.4)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Fear_Outnumbered);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Fear_Wounded);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Fear_Water);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Fear_Weapon);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Fear_Weapon_Melee);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Fear_Weapon_Bow);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Fear_Weapon_Crossbow);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Fear_Weapon_Firearm);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Fear_Weapon_Thrown);

// StateTree events with no message of their own (Step 11)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Event_ThreatWarning);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Event_OrderChanged);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Event_Damaged);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Event_WoundedChanged);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Event_TimePhase);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Event_GroupCommand);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Event_Unfreeze);

// Refusals of B12's requests (Doc02 section 6)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_FailReason_NotServer);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_FailReason_UnknownDuty);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_FailReason_NotFriendly);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_FailReason_FirearmNotAllowed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_FailReason_NotCarried);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_FailReason_PlayerGone);

// Messages (section 10), all server only
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Perception_Detected);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Target_Acquired);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Target_Lost);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Wounded);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Recovered);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Ally_Wounded);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Ally_Died);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Leader_Died);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Group_MoraleChanged);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Retreat);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Phase_Changed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Duty_Changed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Zone_Cleared);

// Combat linked state (PROPOSED, guide Step 20): a boss phase's combat subtree is linked into the state with this tag
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_AI_Combat_Current);

// Senses (section 6)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Perception_Sense_Vision);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Perception_Sense_Hearing);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Perception_Sense_Smell);

// Noise tags (problem 9, A87 item 82). Noise.Firearm is R03's (T_CombatFramework.h): never declare it again
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Noise_Walk);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Noise_Crouch);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Noise_Sprint);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Noise_Fight);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Noise_Build);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Noise_Break);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Noise_ItemDropped);

// Factions (3.5). Faction.Player is the one Player faction; the content leaves live in DefaultGameplayTags.ini
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Faction_Player);
