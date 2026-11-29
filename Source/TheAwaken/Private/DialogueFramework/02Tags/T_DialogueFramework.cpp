// Private/DialogueFramework/02Tags/T_DialogueFramework.cpp
#include "DialogueFramework/02Tags/T_DialogueFramework.h"

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_State_Active,             "Dialogue.State.Active",             "Set on a player while a conversation is open: gates movement, damage and Talk");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_NodeReached,              "Dialogue.NodeReached",              "Message: a node was reached and shown (player, NPC id, node id)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_Completed,                "Dialogue.Completed",                "Message: a conversation ended (player, NPC id, end reason)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_EndReason_Completed,      "Dialogue.EndReason.Completed",      "The last line was read or an end response was chosen");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_EndReason_ClosedByPlayer, "Dialogue.EndReason.ClosedByPlayer", "The player used Back");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_EndReason_Idle,           "Dialogue.EndReason.Idle",           "The idle time ran out");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_EndReason_PlayerLeft,     "Dialogue.EndReason.PlayerLeft",     "The player left, was removed or lost the connection");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_EndReason_NPCDied,        "Dialogue.EndReason.NPCDied",        "The NPC was killed");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_EndReason_FailedStep,     "Dialogue.EndReason.FailedStep",     "The host could not reach the next node (a content mistake)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_EndReason_SessionEnded,   "Dialogue.EndReason.SessionEnded",   "The host ended the server, Start Again, a host change, a load or a travel");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_EndReason_TimedOut,       "Dialogue.EndReason.TimedOut",       "The conversation reached MaxConversationTime (PROPOSED name)");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dialogue_EndReason_SceneTookNPC,   "Dialogue.EndReason.SceneTookNPC",   "A scene listing this NPC took control (PROPOSED name)");
