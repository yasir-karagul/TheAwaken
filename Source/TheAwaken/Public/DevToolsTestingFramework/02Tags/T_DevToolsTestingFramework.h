// Dev Tools and Testing (Doc B22): gameplay tags. Tag strings stay Domain.Noun.Verb; only the C++ variable uses T_ (Doc02 20.2).
#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// B22 guide 3.6 (PROPOSED root): refusals the command router itself raises. An owner's own refusal keeps the owner's tag.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dev_FailReason_NotAuthority);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dev_FailReason_UnknownPlayer);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dev_FailReason_BadArgument);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Dev_FailReason_UnknownCommand);
