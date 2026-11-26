#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// Doc R17 4. Tag strings stay Domain.Noun.Verb; only the C++ variable takes the T_ form (Doc02 20.2).

// Messages
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_SceneStarted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_SceneEnded);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_CuePointReached);

// Source tags: who asked for the scene (Doc R17 3.2)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_Source_Checkpoint);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_Source_Start);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_Source_Volume);

// Fail reasons (Doc R17 4)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_FailReason_UnregisteredSceneTag);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_FailReason_SceneAssetUnresolved);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_FailReason_AlreadyPlaying);
// PROPOSED here
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_FailReason_Busy);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_FailReason_NotAuthority);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Cinematic_FailReason_InvalidPlayer);
