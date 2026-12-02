// Private/SpawnFramework/02Tags/T_SpawnFramework.cpp
#include "SpawnFramework/02Tags/T_SpawnFramework.h"

// Sources (3.2)
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_Source_World, "Spawn.Source.World", "Ambient population");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_Source_EnemyZone, "Spawn.Source.EnemyZone", "Enemy zone residents");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_Source_Dungeon, "Spawn.Source.Dungeon", "Dungeon residents");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_Source_Guard, "Spawn.Source.Guard", "Guards at a respawn (3.3)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_Source_FriendlyNPC, "Spawn.Source.FriendlyNPC", "Friendly NPC respawn (3.6)");

// Refusals (Doc02 section 6)
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_FailReason_LocationBlocked, "Spawn.FailReason.LocationBlocked", "Refused: something solid, or a player too near");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_FailReason_NavMeshInvalid, "Spawn.FailReason.NavMeshInvalid", "Refused: no ground or no nav mesh");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_FailReason_PopulationBudgetExceeded, "Spawn.FailReason.PopulationBudgetExceeded", "Refused: the group is full");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_FailReason_SpawnPointOnCooldown, "Spawn.FailReason.SpawnPointOnCooldown", "Refused: the spawn point is cooling down");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_FailReason_NoEligibleSpawnPoint, "Spawn.FailReason.NoEligibleSpawnPoint", "Refused: no spawn point allows this");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_FailReason_InvalidActorClass, "Spawn.FailReason.InvalidActorClass", "Refused: the unit has no AI class or profile");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_FailReason_NotServerAuthoritative, "Spawn.FailReason.NotServerAuthoritative", "Refused: not the server");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_FailReason_NotAllowedOnDifficulty, "Spawn.FailReason.NotAllowedOnDifficulty", "Refused: no hostile spawn on this difficulty");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_FailReason_GlobalCapReached, "Spawn.FailReason.GlobalCapReached", "Refused: the ambient cap is reached");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_FailReason_TalkLocked, "Spawn.FailReason.TalkLocked", "PROPOSED (guide): the NPC is in a conversation");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_FailReason_AreaNotLoaded, "Spawn.FailReason.AreaNotLoaded", "PROPOSED (guide): the area is not loaded, wait");

// Spawn point states (mirror of E_SpawnPointState, debug and log only)
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_PointState_Idle, "Spawn.PointState.Idle", "Idle");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_PointState_Reserved, "Spawn.PointState.Reserved", "Reserved");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_PointState_Occupied, "Spawn.PointState.Occupied", "Occupied");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_PointState_OnCooldown, "Spawn.PointState.OnCooldown", "Cooling down");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_PointState_Disabled, "Spawn.PointState.Disabled", "Disabled");

// Rules that decided (problem 37, PROPOSED)
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_Rule_Authority, "Spawn.Rule.Authority", "Authority");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_Rule_Difficulty, "Spawn.Rule.Difficulty", "Difficulty");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_Rule_Budget, "Spawn.Rule.Budget", "Group budget");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_Rule_GlobalCap, "Spawn.Rule.GlobalCap", "Global cap");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_Rule_SpawnPoint, "Spawn.Rule.SpawnPoint", "Spawn point");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_Rule_CanSpawnAt, "Spawn.Rule.CanSpawnAt", "CanSpawnAt");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_Rule_RegarrisonWait, "Spawn.Rule.RegarrisonWait", "A player is near the zone");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_Rule_CapTrim, "Spawn.Rule.CapTrim", "Cap trim");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_Rule_DistanceTrim, "Spawn.Rule.DistanceTrim", "Distance trim");

// Messages (PROPOSED), server only
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_ActorSpawned, "Spawn.ActorSpawned", "Message: R14 created an actor");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_ActorDespawned, "Spawn.ActorDespawned", "Message: R14 removed an actor");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_BudgetExhausted, "Spawn.BudgetExhausted", "Message: an ambient group is full");

// Population groups (PROPOSED root; one content leaf per group in DefaultGameplayTags.ini)
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Spawn_Group, "Spawn.Group", "Ambient population group");
