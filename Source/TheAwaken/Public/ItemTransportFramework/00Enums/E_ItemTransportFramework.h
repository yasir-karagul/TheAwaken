#pragma once

#include "CoreMinimal.h"
#include "E_ItemTransportFramework.generated.h"

// B09 §5. Cosmetic only: a rope and a slider are the same mechanism (3.1).
UENUM(BlueprintType)
enum class E_TransportPresentation : uint8{
    Rope,
    Slider
};

// B09 §5 (PROPOSED name, A103/A104). Host only, derived from what is on the line, never saved (3.6).
UENUM(BlueprintType)
enum class E_LineDirection : uint8{
    Free,     // nothing on the line: either direction may start
    AToB,
    BToA
};

// Guide addition: the two ends of a line, in the order of the B01 line record ("the first end defined in the data" = A).
UENUM(BlueprintType)
enum class E_LineEnd : uint8{
    A,
    B
};

// B09 §7 Transport.RideEnded reasons (Arrived, Damaged, LineDestroyed A92; Jumped, Disconnected A99; HealthZero A104).
UENUM(BlueprintType)
enum class E_RideEndReason : uint8{
    Arrived,          // reached the end the ride heads to; released on the feet at the landing spot (3.8)
    Damaged,          // attack damage (Melee, Projectile) actually applied (A94, A107 S5-F33): falls
    LineDestroyed,    // an end piece went, or a regrown tree touched the line (3.5): falls
    Jumped,           // the rider pressed jump (127b): falls
    Disconnected,     // the player left; the host places them at the end the ride heads to (127e)
    HealthZero        // zero health or Downed, from any source (S4-F10): falls, then B02 runs
};

// Guide addition: how a packet left the line. Carried by Transport.PacketArrived.
UENUM(BlueprintType)
enum class E_PacketEndReason : uint8{
    Arrived,          // everything went into the far end's storage
    LandedLoose,      // no storage at the far end, or it was full: some or all of it lies at the landing spot (3.8, ST-06)
    DroppedAtBreak    // the line was destroyed: it fell where it was at that moment (3.10, ST-06)
};
