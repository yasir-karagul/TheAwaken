#pragma once

#include "NativeGameplayTags.h"

// R07 owns only the Locomotion and Character tags. Every other tag belongs to its owner: include the owner's header.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Idle);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Walk);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Sprint);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Crouch);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Jump);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Dodge);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Climb);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Swim);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Dive);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_Squeeze);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_State_RopeRide);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_StateChanged);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_ClimbKind_Ladder);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Locomotion_ClimbKind_Rope);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Character_MeshAssigned);

// TEMPORARY, owner R06 (Progression): R06 declares only the Progression.Ability root today. Move it there when R06 names it.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Progression_Ability_Climbing);
