#include "HarvestStubs.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "CollisionQueryParams.h"
#include "GameFramework/Actor.h"

bool UStubTreeRegrowthSpotQuery::isRegrowthSpotBlocked_Implementation(UObject* worldContext, const FBox& box, FString& blockerName){
    callCount++;
    if(forcedAnswer >= 0){
        blockerName = forcedAnswer == 1 ? TEXT("forced") : FString();
        return forcedAnswer == 1;
    }
    UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    if(world == nullptr){
        return false;
    }
    FCollisionObjectQueryParams objects;
    objects.AddObjectTypesToQuery(ECC_Pawn);
    objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    TArray<FOverlapResult> overlaps;
    world->OverlapMultiByObjectType(overlaps, box.GetCenter(), FQuat::Identity, objects, FCollisionShape::MakeBox(box.GetExtent()));
    for(const FOverlapResult& overlap : overlaps){
        const AActor* actor = overlap.GetActor();
        if(actor != nullptr){
            blockerName = actor->GetName();
            return true;
        }
    }
    return false;
}

int32 UStubTreeRegrowthLineSink::destroyLinesTouchingBox_Implementation(UObject* worldContext, const FBox& box){
    callCount++;
    lastBox = box;
    HARVEST_LOG(Verbose, worldContext, "stub line sink: a regrowing tree box at %s (no lines exist before Doc B09)", *box.GetCenter().ToString());
    return 0;
}
