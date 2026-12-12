#include "DevToolsTestingFramework/02Tags/T_DevToolsTestingFramework.h"

UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dev_FailReason_NotAuthority, "Dev.FailReason.NotAuthority", "A Host dev command from anyone but the host's own player, or a build that does not allow it (B22 3.2, 3.3).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dev_FailReason_UnknownPlayer, "Dev.FailReason.UnknownPlayer", "player= matched no connected player (B22 3.5).");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dev_FailReason_BadArgument, "Dev.FailReason.BadArgument", "A dev command argument could not be read.");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(T_Dev_FailReason_UnknownCommand, "Dev.FailReason.UnknownCommand", "A forwarded name that is not a registered dev command.");
