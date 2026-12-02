// Private/AINPCFramework/02Tags/T_AINPCFramework.cpp
#include "AINPCFramework/02Tags/T_AINPCFramework.h"

// Capabilities (3.1): held as a tag container on the profile
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Capability_CanSee, "AI.Capability.CanSee", "The NPC has sight");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Capability_CanHear, "AI.Capability.CanHear", "The NPC has hearing");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Capability_CanSmell, "AI.Capability.CanSmell", "The NPC has smell (extension point)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Capability_CanUseWeapons, "AI.Capability.CanUseWeapons", "The NPC may select and use weapons");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Capability_CanDodge, "AI.Capability.CanDodge", "The NPC may dodge (R04 ability)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Capability_CanBlock, "AI.Capability.CanBlock", "The NPC may block (R04 ability)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Capability_CanRetreat, "AI.Capability.CanRetreat", "The NPC may retreat");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Capability_CanCarryWounded, "AI.Capability.CanCarryWounded", "The NPC rescues and carries wounded allies (3.9)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Capability_CanLead, "AI.Capability.CanLead", "The NPC may become a group leader");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Capability_CanIssueCommands, "AI.Capability.CanIssueCommands", "The NPC issues intent-level group commands (3.6)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Capability_CanUseCover, "AI.Capability.CanUseCover", "The NPC uses cover");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Capability_CanRecover, "AI.Capability.CanRecover", "PROPOSED (guide): the NPC recovers from its recovery state after recoveryDelaySeconds");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Capability_CanBreach, "AI.Capability.CanBreach", "PROPOSED (guide): the NPC attacks a building piece in its way (3.17 step 4)");

// Duties (3.10). AI.Duty.Current is the linked-asset state tag of the root tree (problem 34)
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Duty_GatherWood, "AI.Duty.GatherWood", "Duty: gather wood");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Duty_GuardBase, "AI.Duty.GuardBase", "Duty: guard the base");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Duty_FollowPlayer, "AI.Duty.FollowPlayer", "Duty: follow the ordering player");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Duty_Patrol, "AI.Duty.Patrol", "Duty: patrol a route");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Duty_Standby, "AI.Duty.Standby", "Duty: stand by at the base post");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Duty_Current, "AI.Duty.Current", "PROPOSED (guide): the linked-asset state the duty subtree is linked into");

// Group commands (3.6, 3.15)
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Command_Attack, "AI.Command.Attack", "Command: attack");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Command_Defend, "AI.Command.Defend", "Command: defend");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Command_Retreat, "AI.Command.Retreat", "Command: retreat");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Command_Follow, "AI.Command.Follow", "Command: follow");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Command_ProtectLeader, "AI.Command.ProtectLeader", "Command: protect the leader");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Command_ProtectLocation, "AI.Command.ProtectLocation", "Command: protect a location");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Command_Regroup, "AI.Command.Regroup", "Command: regroup");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Command_Received, "AI.Command.Received", "Message (server): a member received a group command");

// States (section 6), mirrored on the pawn's ASC as replicated loose tags (TagOnly)
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_State_Fleeing, "AI.State.Fleeing", "State: fleeing");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_State_Warning, "AI.State.Warning", "State: warning others");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_State_Defending, "AI.State.Defending", "State: defending");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_State_Wounded, "AI.State.Wounded", "State: wounded (any wounded state beyond Healthy)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_State_Retreating, "AI.State.Retreating", "State: retreating");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_State_Hiding, "AI.State.Hiding", "PROPOSED (guide): hiding");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_State_Frozen, "AI.State.Frozen", "PROPOSED (guide): held by the controller's hold set");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_State_Suspended, "AI.State.Suspended", "PROPOSED (guide): borrowed by a scene");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_State_Frozen_Scene, "AI.State.Frozen.Scene", "Hold reason: a scene borrows the NPC");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_State_Frozen_Carried, "AI.State.Frozen.Carried", "Hold reason: the NPC is carried");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_State_Frozen_Phase, "AI.State.Frozen.Phase", "Hold reason: hidden outside its activity window");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_State_Frozen_Unattended, "AI.State.Frozen.Unattended", "Hold reason: its target is an unattended player base (3.13)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_State_Frozen_SleepSkip, "AI.State.Frozen.SleepSkip", "Hold reason: a sleep skip runs (A87 item 26)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_State_Frozen_Dev, "AI.State.Frozen.Dev", "Hold reason: Awaken.AI.Freeze");

// Memory record types (3.3)
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Memory_Enemy, "AI.Memory.Enemy", "Record: a sensed or attacking actor");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Memory_Noise, "AI.Memory.Noise", "Record: an unknown noise");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Memory_Body, "AI.Memory.Body", "Record: a known body");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Memory_WoundedAlly, "AI.Memory.WoundedAlly", "Record: a wounded ally");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Memory_Structure, "AI.Memory.Structure", "Record: a structure");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Memory_Resource, "AI.Memory.Resource", "Record: a resource");

// Threat situations: the rows of the 3.11 table (Step 12)
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Situation_AwayOnDuty, "AI.Situation.AwayOnDuty", "Situation: away from base on a duty");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Situation_FollowingPlayer, "AI.Situation.FollowingPlayer", "Situation: following a player");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Situation_OnStandby, "AI.Situation.OnStandby", "Situation: on standby");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Situation_InsideBase, "AI.Situation.InsideBase", "Situation: inside its base or defended site");

// Group roles (3.6)
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Role_Leader, "AI.Role.Leader", "Role: leader");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Role_Commander, "AI.Role.Commander", "Role: commander");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Role_Combat, "AI.Role.Combat", "Role: combat");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Role_Support, "AI.Role.Support", "Role: support");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Role_Scout, "AI.Role.Scout", "Role: scout");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Role_Worker, "AI.Role.Worker", "Role: worker");

// Fear sources that have no other tag (3.4)
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Fear_Outnumbered, "AI.Fear.Outnumbered", "Fear: more hostiles than allies");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Fear_Wounded, "AI.Fear.Wounded", "Fear: being wounded");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Fear_Water, "AI.Fear.Water", "Fear: water");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Fear_Weapon, "AI.Fear.Weapon", "Fear: a weapon type");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Fear_Weapon_Melee, "AI.Fear.Weapon.Melee", "Fear: melee weapons");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Fear_Weapon_Bow, "AI.Fear.Weapon.Bow", "Fear: bows");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Fear_Weapon_Crossbow, "AI.Fear.Weapon.Crossbow", "Fear: crossbows");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Fear_Weapon_Firearm, "AI.Fear.Weapon.Firearm", "Fear: firearms");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Fear_Weapon_Thrown, "AI.Fear.Weapon.Thrown", "Fear: thrown weapons");

// StateTree events with no message of their own (Step 11)
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Event_ThreatWarning, "AI.Event.ThreatWarning", "Event: a threat warning arrived");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Event_OrderChanged, "AI.Event.OrderChanged", "Event: the duty or order changed, re-enter the Duty state");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Event_Damaged, "AI.Event.Damaged", "Event: the NPC took damage");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Event_WoundedChanged, "AI.Event.WoundedChanged", "Event: the wounded state changed");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Event_TimePhase, "AI.Event.TimePhase", "Event: the Time phase changed");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Event_GroupCommand, "AI.Event.GroupCommand", "Event: a group command arrived");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Event_Unfreeze, "AI.Event.Unfreeze", "Event: the last hold reason was removed");

// Refusals of B12's requests (Doc02 section 6)
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_FailReason_NotServer, "AI.FailReason.NotServer", "Refused: not the server");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_FailReason_UnknownDuty, "AI.FailReason.UnknownDuty", "Refused: the profile has no such duty");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_FailReason_NotFriendly, "AI.FailReason.NotFriendly", "Refused: the NPC is not friendly");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_FailReason_FirearmNotAllowed, "AI.FailReason.FirearmNotAllowed", "Refused: NPCs never use firearms (A116)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_FailReason_NotCarried, "AI.FailReason.NotCarried", "Refused: the item is not carried");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_FailReason_PlayerGone, "AI.FailReason.PlayerGone", "Refused: the ordering player is gone");

// Messages (section 10), all server only
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Perception_Detected, "AI.Perception.Detected", "Message: an NPC perceived a subject for the first time");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Target_Acquired, "AI.Target.Acquired", "Message: an NPC acquired a target");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Target_Lost, "AI.Target.Lost", "Message: an NPC lost its target");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Wounded, "AI.Wounded", "Message: an NPC's wounded state changed");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Recovered, "AI.Recovered", "Message: an NPC recovered");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Ally_Wounded, "AI.Ally.Wounded", "Message: a group member was wounded");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Ally_Died, "AI.Ally.Died", "Message: a group member died");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Leader_Died, "AI.Leader.Died", "Message: a group leader died");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Group_MoraleChanged, "AI.Group.MoraleChanged", "Message: a group's morale changed");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Retreat, "AI.Retreat", "Message: a retreat was ordered");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Phase_Changed, "AI.Phase.Changed", "Message: a boss changed phase");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Duty_Changed, "AI.Duty.Changed", "Message: an NPC's duty changed");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Zone_Cleared, "AI.Zone.Cleared", "Message: an enemy zone was cleared");

// Combat linked state (PROPOSED, guide Step 20): a boss phase's combat subtree is linked into the state with this tag
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_AI_Combat_Current, "AI.Combat.Current", "PROPOSED (guide): the linked-asset combat state of the root tree");

// Senses (section 6)
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Perception_Sense_Vision, "Perception.Sense.Vision", "Sense: vision");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Perception_Sense_Hearing, "Perception.Sense.Hearing", "Sense: hearing");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Perception_Sense_Smell, "Perception.Sense.Smell", "Sense: smell");

// Noise tags (problem 9, A87 item 82). Noise.Firearm is R03's (T_CombatFramework.h): never declare it again
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Noise_Walk, "Noise.Walk", "Noise: walking (and climbing, A117)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Noise_Crouch, "Noise.Crouch", "Noise: crouched movement");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Noise_Sprint, "Noise.Sprint", "Noise: sprinting");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Noise_Fight, "Noise.Fight", "Noise: a melee hit");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Noise_Build, "Noise.Build", "Noise: building");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Noise_Break, "Noise.Break", "Noise: breaking");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Noise_ItemDropped, "Noise.ItemDropped", "Noise: an item dropped");

// Factions (3.5). Faction.Player is the one Player faction; the content leaves live in DefaultGameplayTags.ini
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Faction_Player, "Faction.Player", "The one Player faction: every player and everything players built");
