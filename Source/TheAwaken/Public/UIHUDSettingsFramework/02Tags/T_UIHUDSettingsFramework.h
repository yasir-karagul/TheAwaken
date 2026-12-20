#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"


// Native tags (Doc02 20.2). The UI.* root is registered to B17. Settings.Changed is not in the
// Tag Registry yet: add it through the change report (owner B17).
// If another framework already declares one of these tags, do not declare it twice.

UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Request_OpenScreen);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Request_CloseScreen);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Request_ShowRefusal);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Request_ShowConfirm);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Confirm_Answered);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Settings_Changed);

UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_MainMenu);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_SlotSelection);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_NewGameSetup);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_JoinAndHost);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_JoinFailed);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_ServerLobby);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Tablet);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_SavesPendingPrompt);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Options);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Confirm);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Bag);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Container);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Station);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Dialogue);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_ChatEntry);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_Reconnecting);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_HandoverConfirm);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_DeathScreen);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_DownedOverlay);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_RestrainedPrompt);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_Screen_SleepCounter);

UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_Health);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_Stamina);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_Hunger);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_Thirst);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_ExternalArmor);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_Minimap);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_InteractionPrompt);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_PlayerName);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_ChatBox);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_BuildFeedback);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_NoticeLine);
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_UI_HUD_Subtitles);


// Needs a row in DT_ReasonText (Doc R10) and the text key UI.Settings.Controls.KeyReserved.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Reason_Settings_KeyReserved);

// v5, PROPOSED: shown when a Blueprints or Map page is refused while the player is Downed, Restrained, Arriving or dead.
// Needs a row in DT_ReasonText (Doc R10) and the text key Reason.UI.TabletPageBlocked.
UE_DECLARE_GAMEPLAY_TAG_EXTERN(T_Reason_UI_TabletPageBlocked);
