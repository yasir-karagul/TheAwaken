#pragma once

#include "CoreMinimal.h"
#include "ItemTransportFramework/00Enums/E_ItemTransportFramework.h"

class UDA_TransportLinkDefinition;

// Everything about one line that does not change while it exists. Built from the B01 record on the host, or from the
// line actor's replicated points on a client. Plain struct: never replicated, never saved.
struct FS_TransportLineShape{
    FGuid lineId;
    FName definitionId;
    const UDA_TransportLinkDefinition* definition = nullptr;
    FVector pointA = FVector::ZeroVector;
    FVector pointB = FVector::ZeroVector;
    FGuid endPieceIdA;
    FGuid endPieceIdB;
    float length = 0.0f;
    // TraversalDuration (3.1): length / travelSpeed, computed from the placed length (A104).
    float fullDuration = 0.0f;
    bool bothWays = false;
    // One-way lines: where everything goes (3.6).
    E_LineEnd lowerEnd = E_LineEnd::B;

    const FVector& pointOf(E_LineEnd end) const{
        return end == E_LineEnd::A ? pointA : pointB;
    }

    const FGuid& pieceOf(E_LineEnd end) const{
        return end == E_LineEnd::A ? endPieceIdA : endPieceIdB;
    }
};

// Options of a command. Tests and dev commands skip the player checks (range, state), never the line rules.
struct FS_TransportCheckOptions{
    bool skipPlayerChecks = false;
};

// The pure rules of Doc B09. The subsystem and the line actor call these; TransportMathTests.cpp calls the same functions.
struct THEAWAKEN_API FTransportMath{
    // 3.6: an advanced line always; otherwise ends whose heights differ by at most the margin. Inclusive (S4-F35).
    static bool runsBothWays(const FVector& pointA, const FVector& pointB, bool isAdvanced, float heightMargin);
    // 3.6: the end things travel to on a one-way line.
    static E_LineEnd getLowerEnd(const FVector& pointA, const FVector& pointB);
    static E_LineEnd otherEnd(E_LineEnd end);
    // 0 for end A, 1 for end B.
    static float endFraction(E_LineEnd end);
    static E_LineDirection directionToward(E_LineEnd destination);
    // 3.6: a send from storage at `from` (toward the other end). One-way lines: never from the lower end.
    static bool canLeaveFrom(E_LineEnd from, bool bothWays, E_LineEnd lowerEnd);
    // 3.6 (S4-F14): a two-way line carries one direction at a time. Free, or already that way.
    static bool directionAllows(E_LineDirection lineState, E_LineDirection wanted);
    // 3.11: where a ride or a carried item starting at `fraction` goes. One-way: the lower end (A97). Both ways: the
    // closer end, end A on an exact tie (A109 XQ-S7-17); from inside an end zone, the other end (TD13).
    static E_LineEnd getDestinationFrom(float fraction, float length, bool bothWays, E_LineEnd lowerEnd, float endZoneLength);
    // A100: a start partway lasts the share of the line that is left.
    static float travelDuration(float fullDuration, float fromFraction, float toFraction);
    // 3.3: where on the line (0..1) something is at `now`.
    static float fractionAt(double now, double startTime, float duration, float fromFraction, float toFraction);
    static FVector pointAt(const FVector& pointA, const FVector& pointB, float fraction);
    // The fraction of the point of A-B closest to `point`.
    static float projectFraction(const FVector& pointA, const FVector& pointB, const FVector& point);
    // TD12 (S4-F12): the fraction where an aim segment from the eye comes closest to the line.
    static float boardingFraction(const FVector& pointA, const FVector& pointB, const FVector& eye, const FVector& aimDirection, float aimLength);
    // TD18 (A104 B09-03): the straight line, thickened by `radius`, touches the box.
    static bool segmentTouchesBox(const FVector& pointA, const FVector& pointB, float radius, const FBox& box);
    // 3.11: the yaw a rider faces (the direction of travel, flattened). fallbackYaw for a vertical or empty span.
    static float travelYaw(const FVector& pointA, const FVector& pointB, float fromFraction, float toFraction, float fallbackYaw);
    // 3.11: which ride ends leave the rider falling where they are (A92, A94, A97, S4-F10). Arrived and Disconnected place them.
    static bool rideEndFalls(E_RideEndReason reason);
};
