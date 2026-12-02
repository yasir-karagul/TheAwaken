#include "GameFlowSaveSlotFramework/GameFlowSafeSpot.h"
#include "GameFlowSaveSlotFramework/AwakenGameFlowSettings.h"
#include "SaveFramework/SavePoint.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "CollisionQueryParams.h"

namespace{
    // Save Points are placed pieces and the Building registry owns their records (Doc B01 guide BU13.4): the registry is asked first,
    // so an unloaded area counts too. Without Building records (no Save Point piece yet) the loaded ASavePoint actors are used.
    void collectSavePoints(const UWorld* world, TArray<FS_GameFlowSpotCandidate>& candidates){
        if(const UBuildingSubsystem* building = UBuildingSubsystem::get(world)){
            TArray<TPair<FVector, int64>> spots;
            building->getSavePointSpots(spots);
            if(spots.Num() > 0){
                for(const TPair<FVector, int64>& spot : spots){
                    FS_GameFlowSpotCandidate candidate;
                    candidate.location = spot.Key;
                    candidate.placementOrder = spot.Value;
                    candidates.Add(candidate);
                }
                return;
            }
        }
        for(TActorIterator<ASavePoint> iterator(const_cast<UWorld*>(world)); iterator; ++iterator){
            FS_GameFlowSpotCandidate candidate;
            candidate.location = iterator->GetActorLocation();
            candidate.placementOrder = iterator->placementOrder;
            candidates.Add(candidate);
        }
    }
}

int32 FGameFlowSafeSpot::pickNearest(const TArray<FS_GameFlowSpotCandidate>& candidates, const FVector& from){
    int32 best = INDEX_NONE;
    double bestDistance = 0.0;
    for(int32 index = 0; index < candidates.Num(); index++){
        const double distance = FVector::DistSquared(candidates[index].location, from);
        const bool isBetter = best == INDEX_NONE
            || distance < bestDistance
            || (distance == bestDistance && candidates[index].placementOrder < candidates[best].placementOrder);
        if(isBetter){
            best = index;
            bestDistance = distance;
        }
    }
    return best;
}

bool FGameFlowSafeSpot::isUsable(const UWorld* world, const FVector& location, FVector& groundedLocation){
    const UAwakenGameFlowSettings* settings = UAwakenGameFlowSettings::get();
    return isUsable(world, location, settings->spotCapsuleHalfHeight, settings->spotCapsuleRadius, groundedLocation);
}

bool FGameFlowSafeSpot::hasGroundAt(const UWorld* world, const FVector& location){
    if(world == nullptr){
        return false;
    }
    const UAwakenGameFlowSettings* settings = UAwakenGameFlowSettings::get();
    FCollisionQueryParams params(SCENE_QUERY_STAT(GameFlowSafeSpotGround), false);
    for(TActorIterator<APawn> iterator(const_cast<UWorld*>(world)); iterator; ++iterator){
        params.AddIgnoredActor(*iterator);
    }
    FHitResult hit;
    return world->LineTraceSingleByChannel(hit, location + FVector(0.0, 0.0, settings->groundTraceUp), location - FVector(0.0, 0.0, settings->groundTraceDown),
        settings->groundTraceChannel.GetValue(), params);
}

bool FGameFlowSafeSpot::findNearestSavePoint(const UWorld* world, const FVector& from, FVector& savePointLocation){
    TArray<FS_GameFlowSpotCandidate> savePoints;
    collectSavePoints(world, savePoints);
    const int32 nearest = pickNearest(savePoints, from);
    if(nearest == INDEX_NONE){
        return false;
    }
    savePointLocation = savePoints[nearest].location;
    return true;
}

bool FGameFlowSafeSpot::isUsable(const UWorld* world, const FVector& location, float capsuleHalfHeight, float capsuleRadius, FVector& groundedLocation){
    if(world == nullptr){
        return false;
    }
    const UAwakenGameFlowSettings* settings = UAwakenGameFlowSettings::get();
    FCollisionQueryParams params(SCENE_QUERY_STAT(GameFlowSafeSpot), false);

    // Decision D9: pawns never make a spot unusable. A co-op player restored a moment ago, or an idle NPC, may stand where this player saved
    // (two players who saved side by side at a Save Point would otherwise block each other). R13 3.11 is about building pieces and the world.
    // The same ignore list serves both queries below, so a standing pawn is not mistaken for the ground either.
    for(TActorIterator<APawn> iterator(const_cast<UWorld*>(world)); iterator; ++iterator){
        params.AddIgnoredActor(*iterator);
    }

    // 1. Ground: a trace from a little above the spot down. No hit = no ground.
    FHitResult hit;
    const FVector start = location + FVector(0.0, 0.0, settings->groundTraceUp);
    const FVector end = location - FVector(0.0, 0.0, settings->groundTraceDown);
    if(!world->LineTraceSingleByChannel(hit, start, end, settings->groundTraceChannel.GetValue(), params)){
        return false;
    }
    if(hit.bStartPenetrating){
        return false;   // the trace began inside something solid: a piece or a rock stands on the spot
    }

    // 2. Overlap: the pawn capsule, resting on that ground. Anything solid that blocks the channel and overlaps makes the spot unusable.
    groundedLocation = hit.ImpactPoint + FVector(0.0, 0.0, capsuleHalfHeight + settings->spotClearance);
    const FCollisionShape capsule = FCollisionShape::MakeCapsule(capsuleRadius, capsuleHalfHeight);
    return !world->OverlapBlockingTestByChannel(groundedLocation, FQuat::Identity, settings->overlapChannel.GetValue(), capsule, params);
}

bool FGameFlowSafeSpot::findUsableAround(const UWorld* world, const FVector& center, FVector& foundLocation){
    const UAwakenGameFlowSettings* settings = UAwakenGameFlowSettings::get();
    const float ringStep = FMath::Max(1.0f, settings->spotCapsuleRadius * 3.0f);
    constexpr int32 anglesPerRing = 8;
    // A fixed order (inner ring first, angle 0 first), so the same world always gives the same spot.
    for(float radius = ringStep; radius <= settings->safeRestoreFallbackRadius; radius += ringStep){
        for(int32 angleIndex = 0; angleIndex < anglesPerRing; angleIndex++){
            const double angle = UE_DOUBLE_TWO_PI * angleIndex / anglesPerRing;
            const FVector candidate = center + FVector(FMath::Cos(angle) * radius, FMath::Sin(angle) * radius, 0.0);
            if(isUsable(world, candidate, foundLocation)){
                return true;
            }
        }
    }
    return false;
}

FS_GameFlowSpotResult FGameFlowSafeSpot::resolve(const UWorld* world, bool hasWanted, const FVector& wantedLocation, const FVector& gameStartLocation){
    FS_GameFlowSpotResult result;
    FVector usable = FVector::ZeroVector;

    if(hasWanted){
        // Step 1: the player's own saved position.
        if(isUsable(world, wantedLocation, usable)){
            result.location = usable;
            result.rung = E_GameFlowSpotRung::Saved;
            result.found = true;
            return result;
        }
        // Step 3: the nearest Save Point, measured in a straight line from the saved position (no walking path). The player is placed beside it.
        TArray<FS_GameFlowSpotCandidate> savePoints;
        collectSavePoints(world, savePoints);
        const int32 nearest = pickNearest(savePoints, wantedLocation);
        if(nearest != INDEX_NONE && findUsableAround(world, savePoints[nearest].location, usable)){
            result.location = usable;
            result.rung = E_GameFlowSpotRung::NearestSavePoint;
            result.found = true;
            return result;
        }
    }

    // Step 4: the game-start location, with the same overlap and ground test. Blocked: the nearest usable spot within the data radius.
    if(isUsable(world, gameStartLocation, usable)){
        result.location = usable;
        result.rung = E_GameFlowSpotRung::GameStart;
        result.found = true;
        return result;
    }
    if(findUsableAround(world, gameStartLocation, usable)){
        result.location = usable;
        result.rung = E_GameFlowSpotRung::GameStartNearby;
        result.found = true;
        return result;
    }

    // Nothing usable at all. The caller spawns at the game start anyway (nobody is left without a pawn) and logs an error.
    result.location = gameStartLocation;
    result.rung = E_GameFlowSpotRung::Unusable;
    result.found = false;
    return result;
}
