#include "GameFlowSaveSlotFramework/02Tags/T_GameFlowSaveSlotFramework.h"

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_GameFlow_LoadStarted, "GameFlow.LoadStarted", "A load began on this machine: slot name, is it a reload");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_GameFlow_LoadCompleted, "GameFlow.LoadCompleted", "B06 finished its steps: the loading cover may begin to lift");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_GameFlow_ReadyForGameplay, "GameFlow.ReadyForGameplay", "The cover is gone: activate the HUD and push the Gameplay layer");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_GameFlow_WorldRestored, "GameFlow.WorldRestored", "World restore finished (host) or world state received (guest): the environment manager snaps now");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_GameFlow_LoadFailed, "GameFlow.LoadFailed", "A load failed after it began; the payload carries the reason");

UE_DEFINE_GAMEPLAY_TAG(T_GameFlow_FailReason_NotAuthority, "GameFlow.FailReason.NotAuthority");
UE_DEFINE_GAMEPLAY_TAG(T_GameFlow_FailReason_Busy, "GameFlow.FailReason.Busy");
UE_DEFINE_GAMEPLAY_TAG(T_GameFlow_FailReason_NoActiveSlot, "GameFlow.FailReason.NoActiveSlot");
UE_DEFINE_GAMEPLAY_TAG(T_GameFlow_FailReason_LevelNotConfigured, "GameFlow.FailReason.LevelNotConfigured");
UE_DEFINE_GAMEPLAY_TAG(T_GameFlow_FailReason_WorldRestoreFailed, "GameFlow.FailReason.WorldRestoreFailed");
UE_DEFINE_GAMEPLAY_TAG(T_GameFlow_FailReason_PlayerRestoreFailed, "GameFlow.FailReason.PlayerRestoreFailed");