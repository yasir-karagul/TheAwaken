#pragma once
#include "NativeGameplayTags.h"

// Messages (Doc B06 7). All local on every machine (Doc02 19.2).
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_LoadStarted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_LoadCompleted);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_ReadyForGameplay);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_WorldRestored);   // PROPOSED, review B06-B21-2
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_LoadFailed);   // PROPOSED: the cover shows the error (Doc B16 3.6)

// Refusal and failure reasons (PROPOSED family). A Save refusal is forwarded as Save.FailReason.*, never re-labelled.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_FailReason_NotAuthority);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_FailReason_Busy);   // a load is already running
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_FailReason_NoActiveSlot);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_FailReason_LevelNotConfigured);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_FailReason_WorldRestoreFailed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_GameFlow_FailReason_PlayerRestoreFailed);
