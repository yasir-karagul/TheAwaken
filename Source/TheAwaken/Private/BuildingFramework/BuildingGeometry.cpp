#include "BuildingFramework/BuildingGeometry.h"

namespace{
    void getPlanCorners(const FS_BuildingBox& box, FVector2D corners[4]){
        const float radians = FMath::DegreesToRadians(box.yawDegrees);
        const FVector2D axisX(FMath::Cos(radians), FMath::Sin(radians));
        const FVector2D axisY(-axisX.Y, axisX.X);
        const FVector2D centre(box.center.X, box.center.Y);
        const FVector2D alongX = axisX * box.extent.X;
        const FVector2D alongY = axisY * box.extent.Y;
        corners[0] = centre + alongX + alongY;
        corners[1] = centre + alongX - alongY;
        corners[2] = centre - alongX - alongY;
        corners[3] = centre - alongX + alongY;
    }

    bool isSeparatedOn(const FVector2D& axis, const FVector2D first[4], const FVector2D second[4], float padding){
        float firstMin = TNumericLimits<float>::Max();
        float firstMax = -TNumericLimits<float>::Max();
        float secondMin = TNumericLimits<float>::Max();
        float secondMax = -TNumericLimits<float>::Max();
        for(int32 index = 0; index < 4; index++){
            const float firstProjection = FVector2D::DotProduct(first[index], axis);
            const float secondProjection = FVector2D::DotProduct(second[index], axis);
            firstMin = FMath::Min(firstMin, firstProjection);
            firstMax = FMath::Max(firstMax, firstProjection);
            secondMin = FMath::Min(secondMin, secondProjection);
            secondMax = FMath::Max(secondMax, secondProjection);
        }
        return firstMax + padding < secondMin || secondMax + padding < firstMin;
    }

    FVector2D planAxis(float yawDegrees, bool second){
        const float radians = FMath::DegreesToRadians(yawDegrees);
        const FVector2D axisX(FMath::Cos(radians), FMath::Sin(radians));
        if(second){
            return FVector2D(-axisX.Y, axisX.X);
        }
        return axisX;
    }
}

FBox FS_BuildingBox::getAxisAlignedBounds() const{
    const float radians = FMath::DegreesToRadians(yawDegrees);
    const float cosine = FMath::Abs(FMath::Cos(radians));
    const float sine = FMath::Abs(FMath::Sin(radians));
    const FVector planExtent(extent.X * cosine + extent.Y * sine, extent.X * sine + extent.Y * cosine, extent.Z);
    return FBox(center - planExtent, center + planExtent);
}

FS_BuildingBox FS_BuildingBox::expandedBy(float amount) const{
    FS_BuildingBox result = *this;
    result.extent += FVector(amount);
    return result;
}

FS_BuildingBox FS_BuildingBox::shrunkBy(float amount) const{
    FS_BuildingBox result = *this;
    result.extent = (extent - FVector(amount)).ComponentMax(FVector(0.1f));
    return result;
}

FS_BuildingBox FBuildingGeometry::makeBox(const FTransform& transform, const FBox& localBounds){
    FS_BuildingBox box;
    const float yaw = transform.Rotator().Yaw;
    const FVector scale = transform.GetScale3D().GetAbs();
    const FVector localCentre = localBounds.GetCenter() * scale;
    box.extent = localBounds.GetExtent() * scale;
    box.yawDegrees = yaw;
    box.center = transform.GetLocation() + FQuat(FVector::UpVector, FMath::DegreesToRadians(yaw)).RotateVector(localCentre);
    return box;
}

bool FBuildingGeometry::intersects(const FS_BuildingBox& first, const FS_BuildingBox& second, float padding){
    if(first.getMaxZ() + padding < second.getMinZ() || second.getMaxZ() + padding < first.getMinZ()){
        return false;
    }
    FVector2D firstCorners[4];
    FVector2D secondCorners[4];
    getPlanCorners(first, firstCorners);
    getPlanCorners(second, secondCorners);
    const FVector2D axes[4] = {
        planAxis(first.yawDegrees, false), planAxis(first.yawDegrees, true),
        planAxis(second.yawDegrees, false), planAxis(second.yawDegrees, true)
    };
    for(const FVector2D& axis : axes){
        if(isSeparatedOn(axis, firstCorners, secondCorners, padding)){
            return false;
        }
    }
    return true;
}

bool FBuildingGeometry::canSupport(const FS_BuildingBox& supporter, bool supporterProvidesSupport, const FS_BuildingBox& supported, bool supportedCanHang, float verticalTolerance){
    if(!supporterProvidesSupport){
        return false;   // a ladder or climbing rope is a leaf (3.15)
    }
    if(supporter.getMinZ() <= supported.getMinZ() + verticalTolerance){
        return true;    // below or level: a floor under a wall, two walls side by side
    }
    // A lantern or a climbing rope hangs from the piece above it.
    return supportedCanHang && supporter.getMinZ() >= supported.getMaxZ() - verticalTolerance;
}

bool FBuildingGeometry::isYawOnly(const FRotator& rotation, float toleranceDegrees){
    return FMath::Abs(FRotator::NormalizeAxis(rotation.Pitch)) <= toleranceDegrees && FMath::Abs(FRotator::NormalizeAxis(rotation.Roll)) <= toleranceDegrees;
}
