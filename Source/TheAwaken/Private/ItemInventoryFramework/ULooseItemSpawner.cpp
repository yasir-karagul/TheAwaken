#include "ItemInventoryFramework/ULooseItemSpawner.h"
#include "ItemInventoryFramework/ALooseItemActor.h"
#include "ItemInventoryFramework/InventoryLog.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"

AActor* ULooseItemSpawner::spawnLooseItem_Implementation(APlayerState* instigatorPlayer, const FS_InventoryEntry& entry, FVector location){
    UWorld* world = instigatorPlayer != nullptr ? instigatorPlayer->GetWorld() : GetWorld();
    if(world == nullptr || entry.itemId.IsNone() || entry.totalQuantity < 1){
        return nullptr;
    }
    // A golden-angle spiral around the first point of the frame: unit n sits sqrt(n) * 25 cm out, so ten units fit in about 80 cm.
    if(spreadFrame == GFrameCounter && FVector::DistSquared(spreadOrigin, location) < FMath::Square(10.0f)){
        spreadIndex++;
        const float radius = 25.0f * FMath::Sqrt(static_cast<float>(spreadIndex));
        const float angle = spreadIndex * 2.39996f;
        location += FVector(FMath::Cos(angle) * radius, FMath::Sin(angle) * radius, 0.0f);
    }else{
        spreadFrame = GFrameCounter;
        spreadOrigin = location;
        spreadIndex = 0;
    }
    FActorSpawnParameters parameters;
    parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    ALooseItemActor* looseItem = world->SpawnActor<ALooseItemActor>(location, FRotator::ZeroRotator, parameters);
    if(looseItem != nullptr){
        looseItem->setEntry(entry);
        INVENTORY_LOG(Log, world, "Loose item %s x%d at %s", *entry.itemId.ToString(), entry.totalQuantity, *location.ToCompactString());
    }
    return looseItem;
}
