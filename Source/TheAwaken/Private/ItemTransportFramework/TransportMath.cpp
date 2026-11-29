#include "ItemTransportFramework/TransportMath.h"

bool FTransportMath::runsBothWays(const FVector& pointA, const FVector& pointB, bool isAdvanced, float heightMargin){
    return isAdvanced || FMath::Abs(pointA.Z - pointB.Z) <= heightMargin;
}

E_LineEnd FTransportMath::getLowerEnd(const FVector& pointA, const FVector& pointB){
    return pointB.Z <= pointA.Z ? E_LineEnd::B : E_LineEnd::A;
}

E_LineEnd FTransportMath::otherEnd(E_LineEnd end){
    return end == E_LineEnd::A ? E_LineEnd::B : E_LineEnd::A;
}

float FTransportMath::endFraction(E_LineEnd end){
    return end == E_LineEnd::A ? 0.0f : 1.0f;
}

E_LineDirection FTransportMath::directionToward(E_LineEnd destination){
    return destination == E_LineEnd::B ? E_LineDirection::AToB : E_LineDirection::BToA;
}

bool FTransportMath::canLeaveFrom(E_LineEnd from, bool bothWays, E_LineEnd lowerEnd){
    return bothWays || from != lowerEnd;
}

bool FTransportMath::directionAllows(E_LineDirection lineState, E_LineDirection wanted){
    return lineState == E_LineDirection::Free || lineState == wanted;
}

E_LineEnd FTransportMath::getDestinationFrom(float fraction, float length, bool bothWays, E_LineEnd lowerEnd, float endZoneLength){
    if(!bothWays){
        return lowerEnd;
    }
    const float clamped = FMath::Clamp(fraction, 0.0f, 1.0f);
    const float toA = clamped * length;
    const float toB = (1.0f - clamped) * length;
    // TD13: a player standing at an end goes to the far end.
    if(toA <= endZoneLength && toA < toB){
        return E_LineEnd::B;
    }
    if(toB <= endZoneLength && toB < toA){
        return E_LineEnd::A;
    }
    // A109: the closer end; the first defined end (A) on an exact tie.
    return toB < toA ? E_LineEnd::B : E_LineEnd::A;
}

float FTransportMath::travelDuration(float fullDuration, float fromFraction, float toFraction){
    return fullDuration * FMath::Abs(toFraction - fromFraction);
}

float FTransportMath::fractionAt(double now, double startTime, float duration, float fromFraction, float toFraction){
    if(duration <= KINDA_SMALL_NUMBER){
        return toFraction;
    }
    const float alpha = FMath::Clamp(static_cast<float>((now - startTime) / duration), 0.0f, 1.0f);
    return FMath::Lerp(fromFraction, toFraction, alpha);
}

FVector FTransportMath::pointAt(const FVector& pointA, const FVector& pointB, float fraction){
    return FMath::Lerp(pointA, pointB, FMath::Clamp(fraction, 0.0f, 1.0f));
}

float FTransportMath::projectFraction(const FVector& pointA, const FVector& pointB, const FVector& point){
    const FVector span = pointB - pointA;
    const double lengthSquared = span.SizeSquared();
    if(lengthSquared <= KINDA_SMALL_NUMBER){
        return 0.0f;
    }
    return FMath::Clamp(static_cast<float>(FVector::DotProduct(point - pointA, span) / lengthSquared), 0.0f, 1.0f);
}

float FTransportMath::boardingFraction(const FVector& pointA, const FVector& pointB, const FVector& eye, const FVector& aimDirection, float aimLength){
    FVector onLine = pointA;
    FVector onAim = eye;
    FMath::SegmentDistToSegmentSafe(pointA, pointB, eye, eye + aimDirection.GetSafeNormal() * aimLength, onLine, onAim);
    return projectFraction(pointA, pointB, onLine);
}

bool FTransportMath::segmentTouchesBox(const FVector& pointA, const FVector& pointB, float radius, const FBox& box){
    const FBox grown = box.ExpandBy(radius);
    if(grown.IsInside(pointA) || grown.IsInside(pointB)){
        return true;
    }
    const FVector span = pointB - pointA;
    if(span.IsNearlyZero()){
        return false;
    }
    return FMath::LineBoxIntersection(grown, pointA, pointB, span);
}

float FTransportMath::travelYaw(const FVector& pointA, const FVector& pointB, float fromFraction, float toFraction, float fallbackYaw){
    FVector travel = pointAt(pointA, pointB, toFraction) - pointAt(pointA, pointB, fromFraction);
    travel.Z = 0.0f;
    return travel.IsNearlyZero() ? fallbackYaw : travel.Rotation().Yaw;
}

bool FTransportMath::rideEndFalls(E_RideEndReason reason){
    return reason != E_RideEndReason::Arrived && reason != E_RideEndReason::Disconnected;
}
