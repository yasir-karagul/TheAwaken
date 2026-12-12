#include "CheckpointRespawnFramework/DeathBagSubsystem.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "CheckpointRespawnFramework/DA_CheckpointRules.h"
#include "CheckpointRespawnFramework/DeathBagActor.h"
#include "GameFlowSaveSlotFramework/GameFlowSafeSpot.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "StructUtils/InstancedStruct.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"

UDeathBagSubsystem* UDeathBagSubsystem::get(const UObject* worldContext){
    const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    return world != nullptr ? world->GetSubsystem<UDeathBagSubsystem>() : nullptr;
}

bool UDeathBagSubsystem::DoesSupportWorldType(const EWorldType::Type worldType) const{
    return worldType == EWorldType::Game || worldType == EWorldType::PIE;
}

void UDeathBagSubsystem::Deinitialize(){
    bags.Reset();
    views.Reset();
    Super::Deinitialize();
}

bool UDeathBagSubsystem::createBag(const FGuid& bagId, const FGuid& ownerCharacterId, const FVector& location){
    if(!UBFL_Inventory::isServerWorld(this) || !bagId.IsValid() || bags.Contains(bagId)){
        return false;
    }
    // 10.2 step 1: the record and its actor first (empty), so the move that follows always has a place to go.
    FS_BagInfo info;
    info.isValid = true;
    info.bagId = bagId;
    info.ownerCharacterId = ownerCharacterId;
    info.location = location;
    bags.Add(bagId, info);
    if(spawnView(info) == nullptr && GetWorld() != nullptr){
        bags.Remove(bagId);
        return false;   // R01 deletes what it created and the detach fails atomically (S2-F04)
    }
    CHECKPOINT_LOG(Log, this, "Bag %s of character %s lies at %s", *bagId.ToString(), *ownerCharacterId.ToString(), *location.ToCompactString());
    return true;
}

void UDeathBagSubsystem::setBagContents(const FGuid& bagId, const FS_BagContents& contents){
    if(FS_BagInfo* info = bags.Find(bagId)){
        info->contents = contents;   // host only; the actor never replicates contents (Q-S2-05)
    }
}

FS_BagInfo UDeathBagSubsystem::findBag(const FGuid& bagId) const{
    const FS_BagInfo* info = bags.Find(bagId);
    return info != nullptr ? *info : FS_BagInfo();
}

FS_BagInfo UDeathBagSubsystem::findBagOwnedBy(const FGuid& ownerCharacterId) const{
    for(const TPair<FGuid, FS_BagInfo>& entry : bags){
        if(entry.Value.ownerCharacterId == ownerCharacterId){
            return entry.Value;
        }
    }
    return FS_BagInfo();
}

void UDeathBagSubsystem::deleteBag(const FGuid& bagId){
    bags.Remove(bagId);
    removeView(bagId);
}

TArray<FGuid> UDeathBagSubsystem::removeBagsOwnedBy(const FGuid& ownerCharacterId){
    TArray<FGuid> inventoryIds;
    TArray<FGuid> doomed;
    for(const TPair<FGuid, FS_BagInfo>& entry : bags){
        if(entry.Value.ownerCharacterId == ownerCharacterId){
            doomed.Add(entry.Key);
            inventoryIds.Add(entry.Value.contents.inventoryId);
        }
    }
    for(const FGuid& bagId : doomed){
        deleteBag(bagId);   // removed completely (fifth amendment, EX7): nobody else may ever pick it up
    }
    return inventoryIds;
}

void UDeathBagSubsystem::getBagRecordsForSave(TArray<FS_BagRecord>& outBags) const{
    // §12: every unclaimed bag with its owner's identity (a CharacterID, A94), so a non-host's bag survives the host reloading.
    for(const TPair<FGuid, FS_BagInfo>& entry : bags){
        FS_BagRecord record;
        record.bagID = entry.Value.bagId;
        record.ownerCharacterID = entry.Value.ownerCharacterId;
        record.location = entry.Value.location;
        record.contents = FInstancedStruct::Make(entry.Value.contents);
        outBags.Add(record);
    }
}

void UDeathBagSubsystem::restoreBagRecords(const TArray<FS_BagRecord>& records){
    TArray<FGuid> existing;
    bags.GetKeys(existing);
    for(const FGuid& bagId : existing){
        deleteBag(bagId);
    }
    for(const FS_BagRecord& record : records){
        const FS_BagContents* contents = record.contents.GetPtr<FS_BagContents>();   // GetPtr: a renamed struct is skipped, never a crash
        if(contents == nullptr){
            CHECKPOINT_LOG(Warning, this, "Restore: bag %s has no readable contents and is skipped", *record.bagID.ToString());
            continue;
        }
        FS_BagInfo info;
        info.isValid = true;
        info.bagId = record.bagID;
        info.ownerCharacterId = record.ownerCharacterID;
        info.location = record.location;
        info.contents = *contents;
        bags.Add(info.bagId, info);
        spawnView(info);
    }
    CHECKPOINT_LOG(Log, this, "Bags restored: %d", bags.Num());
}

ADeathBagActor* UDeathBagSubsystem::spawnView(const FS_BagInfo& info){
    UWorld* world = GetWorld();
    if(world == nullptr){
        return nullptr;
    }
    removeView(info.bagId);
    const FTransform transform(info.location);
    ADeathBagActor* actor = world->SpawnActorDeferred<ADeathBagActor>(ADeathBagActor::StaticClass(), transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(actor == nullptr){
        return nullptr;
    }
    actor->setup(info.bagId, info.ownerCharacterId);
    actor->FinishSpawning(transform);
    views.Add(info.bagId, actor);
    return actor;
}

void UDeathBagSubsystem::removeView(const FGuid& bagId){
    TWeakObjectPtr<ADeathBagActor> actor;
    if(views.RemoveAndCopyValue(bagId, actor) && actor.IsValid()){
        actor->Destroy();
    }
}

ADeathBagActor* UDeathBagSubsystem::findView(const FGuid& bagId) const{
    const TWeakObjectPtr<ADeathBagActor>* found = views.Find(bagId);
    return found != nullptr ? found->Get() : nullptr;
}

const TMap<FGuid, FS_BagInfo>& UDeathBagSubsystem::getBags() const{
    return bags;
}

void UDeathBagSubsystem::resettleBagsNear(const FVector& location, float radius){
    TArray<FGuid> nearby;
    for(const TPair<FGuid, FS_BagInfo>& entry : bags){
        if(FVector::DistSquared(entry.Value.location, location) <= FMath::Square(radius)){
            nearby.Add(entry.Key);
        }
    }
    for(const FGuid& bagId : nearby){
        resettleBag(bagId);
    }
}

void UDeathBagSubsystem::resettleBag(const FGuid& bagId){
    FS_BagInfo* info = bags.Find(bagId);
    UWorld* world = GetWorld();
    if(info == nullptr || world == nullptr){
        return;
    }
    // S2-F17: static; if what it rests on went away it settles straight DOWN once, never floats or slides.
    FHitResult hit;
    FCollisionQueryParams params(SCENE_QUERY_STAT(DeathBagSettle), false, findView(bagId));
    const FVector start = info->location + FVector(0.0f, 0.0f, 20.0f);
    const FVector end = info->location - FVector(0.0f, 0.0f, 100000.0f);
    FVector wanted = world->LineTraceSingleByChannel(hit, start, end, ECC_WorldStatic, params) ? hit.ImpactPoint : info->location;
    // Over water or lava (or no ground at all): the nearest valid ground within bagResettleRadius (S2-F17), else the ladder of
    // the drop (R13 3.11: the nearest Save Point, then the game start).
    FVector usable;
    FVector settled = wanted;
    if(!FGameFlowSafeSpot::isUsable(world, wanted, usable)){
        bool found = false;
        const float radius = UDA_CheckpointRules::get()->bagResettleRadius;
        for(float ring = 100.0f; ring <= radius && !found; ring += 100.0f){
            for(int32 step = 0; step < 8 && !found; step++){
                const FVector candidate = wanted + FRotator(0.0f, step * 45.0f, 0.0f).Vector() * ring;
                found = FGameFlowSafeSpot::isUsable(world, candidate, usable);
            }
        }
        if(!found){
            const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(this);
            const FVector gameStart = checkpoints != nullptr ? checkpoints->getGameStartTransform().GetLocation() : FVector::ZeroVector;
            usable = FGameFlowSafeSpot::resolve(world, true, wanted, gameStart).location;
        }
        settled = snapToGround(world, usable);
    }
    if(!settled.Equals(info->location, 1.0f)){
        info->location = settled;
        if(ADeathBagActor* actor = findView(bagId)){
            actor->wakeAndMove(settled);   // FIX-5: the bag is dormant
        }
        CHECKPOINT_LOG(Log, this, "Bag %s settled at %s", *bagId.ToString(), *settled.ToCompactString());
    }
}

FVector UDeathBagSubsystem::snapToGround(const UWorld* world, const FVector& location){
    if(world == nullptr){
        return location;
    }
    FHitResult hit;
    const FCollisionQueryParams params(SCENE_QUERY_STAT(DeathBagGround), false);
    const FVector start = location + FVector(0.0f, 0.0f, 20.0f);
    const FVector end = location - FVector(0.0f, 0.0f, 100000.0f);
    return world->LineTraceSingleByChannel(hit, start, end, ECC_WorldStatic, params) ? hit.ImpactPoint : location;
}
