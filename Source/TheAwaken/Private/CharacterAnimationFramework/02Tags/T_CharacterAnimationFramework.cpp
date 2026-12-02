#include "CharacterAnimationFramework/02Tags/T_CharacterAnimationFramework.h"

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Locomotion_State_Idle, "Locomotion.State.Idle", "R07 5: mirror of E_LocomotionState (a replicated loose tag)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Locomotion_State_Walk, "Locomotion.State.Walk", "R07 5");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Locomotion_State_Sprint, "Locomotion.State.Sprint", "R07 5");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Locomotion_State_Crouch, "Locomotion.State.Crouch", "R07 5");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Locomotion_State_Jump, "Locomotion.State.Jump", "R07 5");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Locomotion_State_Dodge, "Locomotion.State.Dodge", "R07 5 (R04-R08-IG5)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Locomotion_State_Climb, "Locomotion.State.Climb", "R07 5: blocks sprint, crouch, attacks and weapons (problem 9)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Locomotion_State_Swim, "Locomotion.State.Swim", "R07 5");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Locomotion_State_Dive, "Locomotion.State.Dive", "R07 5");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Locomotion_State_Squeeze, "Locomotion.State.Squeeze", "R07 5");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Locomotion_State_RopeRide, "Locomotion.State.RopeRide", "R07 5: blocks sprint, crouch and attacks (problem 9)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Locomotion_StateChanged, "Locomotion.StateChanged", "R07 5: message, local on every machine");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Locomotion_ClimbKind_Ladder, "Locomotion.ClimbKind.Ladder", "R07 3.17 (PROPOSED, A117)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Locomotion_ClimbKind_Rope, "Locomotion.ClimbKind.Rope", "R07 3.17 (PROPOSED, A117)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Character_MeshAssigned, "Character.MeshAssigned", "R07 3.1: message, local on every machine");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Progression_Ability_Climbing, "Progression.Ability.Climbing", "R07 3.7: free climb on special surfaces. TEMPORARY here, owner R06");
