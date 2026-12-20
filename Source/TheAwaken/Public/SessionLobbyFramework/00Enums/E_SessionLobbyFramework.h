#pragma once
#include "CoreMinimal.h"
#include "E_SessionLobbyFramework.generated.h"

/** B20 3.2. Small and closed (Doc02 3). */
UENUM(BlueprintType)
enum class E_SessionVisibility : uint8{
    Open,
    Locked,
    Hidden
};

UENUM(BlueprintType)
enum class E_SessionPhase : uint8{
    Idle,
    Lobby,      // host: room open, world not started. Guest: connecting
    Starting,   // host: the world is loading
    Running,    // host: ReadyForGameplay has fired. Guest: in the world
    Ending
};

UENUM(BlueprintType)
enum class E_SessionRole : uint8{
    None,
    Host,
    Guest
};

UENUM(BlueprintType)
enum class E_JoinRoute : uint8{
    List,
    Link
};

UENUM(BlueprintType)
enum class E_LeaveCause : uint8{
    LeftByChoice,
    ConnectionLost,
    Removed,
    RestoreFailed,   // the host admitted the connection and its character could not be restored (Step 13)
    Banned
};

/** Host side, one per identity. Connected and Dropped hold a seat. Away holds none (B20 3.5).
 *  Admitting is gone: admissions live in their own map (Step 9, correction to Step 2). */
UENUM(BlueprintType)
enum class E_SlotState : uint8{
    Connected,
    Dropped,
    Away
};

/** Step 20b (tablet, PROPOSED). What the Server Friends Invite tab may do with a listed friend. */
UENUM(BlueprintType)
enum class E_FriendStatus : uint8{
    Online,           // can be invited
    InAnotherGame     // listed, but the Invite button is off
};

/** Host handover (Step 18). Host side runs None, Requested, Exporting, Offered, Copying. */
UENUM(BlueprintType)
enum class E_HandoverPhase : uint8{
    None,
    Requested,
    Exporting,
    Offered,
    Copying
};
