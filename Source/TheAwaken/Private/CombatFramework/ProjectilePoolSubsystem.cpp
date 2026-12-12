#include "CombatFramework/ProjectilePoolSubsystem.h"
#include "CombatFramework/AwakenProjectile.h"
#include "CombatFramework/UCombatSettings.h"
#include "Engine/World.h"

UProjectilePoolSubsystem* UProjectilePoolSubsystem::get(const UObject* worldContext){
    const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    return world != nullptr ? world->GetSubsystem<UProjectilePoolSubsystem>() : nullptr;
}

void UProjectilePoolSubsystem::Deinitialize(){
    pools.Reset();   // the actors go with the world
    Super::Deinitialize();
}

AAwakenProjectile* UProjectilePoolSubsystem::acquire(TSubclassOf<AAwakenProjectile> projectileClass, const FTransform& transform, AActor* owner){
    UWorld* world = GetWorld();
    if(world == nullptr || projectileClass == nullptr){
        return nullptr;
    }
    if(TArray<TWeakObjectPtr<AAwakenProjectile>>* pool = pools.Find(projectileClass.Get())){
        while(pool->Num() > 0){
            AAwakenProjectile* pooled = pool->Pop(EAllowShrinking::No).Get();
            if(pooled != nullptr && IsValid(pooled)){
                pooled->SetOwner(owner);
                pooled->SetActorTransform(transform, false, nullptr, ETeleportType::TeleportPhysics);
                return pooled;
            }
        }
    }
    FActorSpawnParameters parameters;
    parameters.Owner = owner;
    parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AAwakenProjectile* spawned = world->SpawnActor<AAwakenProjectile>(projectileClass, transform, parameters);
    if(spawned != nullptr){
        spawnedCount++;
    }
    return spawned;
}

void UProjectilePoolSubsystem::release(AAwakenProjectile* projectile){
    if(projectile == nullptr || !IsValid(projectile)){
        return;
    }
    const UWorld* world = GetWorld();
    const UCombatSettings* settings = UCombatSettings::get();
    const int32 limit = settings != nullptr ? settings->projectilePoolSize : 32;
    TArray<TWeakObjectPtr<AAwakenProjectile>>& pool = pools.FindOrAdd(projectile->GetClass());
    if(world == nullptr || world->bIsTearingDown || pool.Num() >= limit){
        projectile->Destroy();
        return;
    }
    projectile->SetActorHiddenInGame(true);
    projectile->SetActorTickEnabled(false);
    projectile->SetOwner(nullptr);
    pool.Add(projectile);
}

int32 UProjectilePoolSubsystem::countPooled(TSubclassOf<AAwakenProjectile> projectileClass) const{
    const TArray<TWeakObjectPtr<AAwakenProjectile>>* pool = pools.Find(projectileClass.Get());
    return pool != nullptr ? pool->Num() : 0;
}
