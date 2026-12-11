#pragma once
#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

// Reasons (B16 3.1)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Reason_MenuToWorld);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Reason_ReloadSave);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Reason_JoinSession);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Reason_SubLevelEntry);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Reason_StartAgain);   // PROPOSED, B17 3.15 and B20 3.12 (open item 14)

// Gates (B16 3.3)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Gate_MapLoaded);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Gate_SaveRestored);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Gate_PawnReady);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Gate_CharacterRestored);   // PROPOSED name, missing from the registry
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Gate_GroundReady);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Gate_ShadersReady);   // FIX-6 (D10): PSO precaching and the FIX-7 preload are done, or the time limit passed
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Gate_WorldStateReceived);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Gate_SleepSkipDone);

// Fail reasons (PROPOSED, Doc02 section 6: a failure is explained by a tag)
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_FailReason_GateTimeout);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_FailReason_MapLoadFailed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_FailReason_SaveInvalid);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_FailReason_SaveAndBackupRefused);

// Message channels (PROPOSED, Doc02 11): the four events, local to each machine. Payload FS_LoadingMessage.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Finished);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_Failed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_RetryRequested);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Loading_ReturnToMenuRequested);
