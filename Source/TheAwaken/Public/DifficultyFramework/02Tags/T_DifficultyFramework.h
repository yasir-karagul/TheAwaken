// Difficulty Framework (Doc B13): gameplay tags.
// Tag strings stay Domain.Noun.Verb; only the C++ variable uses T_ (Doc02 20.2).
#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// Message channel: raised on every machine when the difficulty changes (Doc02 19.2).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Difficulty_Changed);

// Identifier tags: asset lookup and the save header.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Difficulty_Normal);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Difficulty_Hard);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Difficulty_Survival);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Difficulty_Peaceful);

// Refusal reasons returned by requestChangeDifficulty (Doc02 6). Both PROPOSED.
// The UI turns them into text through a text key (Doc R10).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Difficulty_FailReason_NotAuthority);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Difficulty_FailReason_PeacefulLocked);
