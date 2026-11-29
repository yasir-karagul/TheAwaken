#pragma once

#include "CoreMinimal.h"

// BD4: every piece stands upright and turns about Z only, so its support box is a rectangle in plan plus a height interval.
struct THEAWAKEN_API FS_BuildingBox{
    FVector center = FVector::ZeroVector;
    // Half size, always positive.
    FVector extent = FVector::ZeroVector;
    float yawDegrees = 0.0f;

    float getMinZ() const{
        return center.Z - extent.Z;
    }

    float getMaxZ() const{
        return center.Z + extent.Z;
    }

    FQuat getRotation() const{
        return FQuat(FVector::UpVector, FMath::DegreesToRadians(yawDegrees));
    }

    // An axis-aligned box that contains this one. For index lookups only.
    FBox getAxisAlignedBounds() const;
    FS_BuildingBox expandedBy(float amount) const;
    // Never below a tiny positive size, so a thin piece keeps a volume.
    FS_BuildingBox shrunkBy(float amount) const;
};

struct THEAWAKEN_API FBuildingGeometry{
    // localBounds is the definition's supportBounds (mesh space). Uses the transform's location, yaw and scale; pitch and roll are ignored (BD4).
    static FS_BuildingBox makeBox(const FTransform& transform, const FBox& localBounds);
    // True when the boxes overlap or are closer than padding: a separating-axis test in plan, an interval test in height.
    static bool intersects(const FS_BuildingBox& first, const FS_BuildingBox& second, float padding);
    // BD5. Call only for boxes that already touch. A supporter gives support when its bottom is not above the other's bottom,
    // or when the other piece can hang below it and the supporter is above.
    static bool canSupport(const FS_BuildingBox& supporter, bool supporterProvidesSupport, const FS_BuildingBox& supported, bool supportedCanHang, float verticalTolerance);
    // BD4 data rule.
    static bool isYawOnly(const FRotator& rotation, float toleranceDegrees = 0.5f);
};
