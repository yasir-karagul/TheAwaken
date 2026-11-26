#include "SessionLobbyFramework/02Tags/T_SessionLobbyFramework.h"

UE_DEFINE_GAMEPLAY_TAG(T_Session_Opened, "Session.Opened");
UE_DEFINE_GAMEPLAY_TAG(T_Session_PlayerJoined, "Session.PlayerJoined");
UE_DEFINE_GAMEPLAY_TAG(T_Session_PlayerLeft, "Session.PlayerLeft");
UE_DEFINE_GAMEPLAY_TAG(T_Session_Ended, "Session.Ended");
UE_DEFINE_GAMEPLAY_TAG(T_Session_Removed, "Session.Removed");
UE_DEFINE_GAMEPLAY_TAG(T_Session_Reconnecting, "Session.Reconnecting");
UE_DEFINE_GAMEPLAY_TAG(T_Session_ReconnectFailed, "Session.ReconnectFailed");
UE_DEFINE_GAMEPLAY_TAG(T_Session_HandoverRequested, "Session.HandoverRequested");
UE_DEFINE_GAMEPLAY_TAG(T_Session_Chat_Message, "Session.Chat.Message");

UE_DEFINE_GAMEPLAY_TAG(T_Session_EndReason_HostQuit, "Session.EndReason.HostQuit");
UE_DEFINE_GAMEPLAY_TAG(T_Session_EndReason_ConnectionLost, "Session.EndReason.ConnectionLost");
UE_DEFINE_GAMEPLAY_TAG(T_Session_EndReason_Removed, "Session.EndReason.Removed");
UE_DEFINE_GAMEPLAY_TAG(T_Session_EndReason_Banned, "Session.EndReason.Banned");
UE_DEFINE_GAMEPLAY_TAG(T_Session_EndReason_HostHandover, "Session.EndReason.HostHandover");
UE_DEFINE_GAMEPLAY_TAG(T_Session_EndReason_PlatformError, "Session.EndReason.PlatformError");

UE_DEFINE_GAMEPLAY_TAG(T_Session_JoinFailReason_NotAccepting, "Session.JoinFailReason.NotAccepting");
UE_DEFINE_GAMEPLAY_TAG(T_Session_FailReason_Offline, "Session.FailReason.Offline");
UE_DEFINE_GAMEPLAY_TAG(T_Session_FailReason_NotHost, "Session.FailReason.NotHost");
UE_DEFINE_GAMEPLAY_TAG(T_Session_FailReason_WrongPhase, "Session.FailReason.WrongPhase");
UE_DEFINE_GAMEPLAY_TAG(T_Session_FailReason_UnknownPlayer, "Session.FailReason.UnknownPlayer");
UE_DEFINE_GAMEPLAY_TAG(T_Session_FailReason_SavesPending, "Session.FailReason.SavesPending");
UE_DEFINE_GAMEPLAY_TAG(T_Session_FailReason_NoPlatformAccount, "Session.FailReason.NoPlatformAccount");
UE_DEFINE_GAMEPLAY_TAG(T_Session_FailReason_PlatformError, "Session.FailReason.PlatformError");
UE_DEFINE_GAMEPLAY_TAG(T_Session_FailReason_HandoverBusy, "Session.FailReason.HandoverBusy");
UE_DEFINE_GAMEPLAY_TAG(T_Session_FailReason_HandoverNoRoom, "Session.FailReason.HandoverNoRoom");
UE_DEFINE_GAMEPLAY_TAG(T_Session_FailReason_HandoverFailed, "Session.FailReason.HandoverFailed");
UE_DEFINE_GAMEPLAY_TAG(T_Session_FailReason_HandoverDeclined, "Session.FailReason.HandoverDeclined");
