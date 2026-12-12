#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "ProjectilePoolSubsystem.generated.h"

class AAwakenProjectile;

// D9 rule 1: "The host's arrow stops replicating and is pooled." One pool per projectile class, per world, on every machine
// (the host's arrows and bullets, and the local arrow copies of D9). A finished projectile is hidden, stops ticking and waits
// here instead of being destroyed; the next shot of that class reuses it. Size: UCombatSettings::projectilePoolSize per class.
UCLASS()
class THEAWAKEN_API UProjectilePoolSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    static UProjectilePoolSubsystem* get(const UObject* worldContext);

    virtual void Deinitialize() override;

    // A projectile of exactly this class: a pooled one placed at `transform`, or a new one (spawned, BeginPlay done). Not launched yet.
    AAwakenProjectile* acquire(TSubclassOf<AAwakenProjectile> projectileClass, const FTransform& transform, AActor* owner);
    // Takes a finished projectile back (hidden, no tick, no owner). Destroys it instead when its class pool is full.
    void release(AAwakenProjectile* projectile);

    // Tests and the dev view.
    int32 countPooled(TSubclassOf<AAwakenProjectile> projectileClass) const;
    int32 getSpawnedCount() const{
        return spawnedCount;
    }

private:
    TMap<TObjectPtr<UClass>, TArray<TWeakObjectPtr<AAwakenProjectile>>> pools;
    int32 spawnedCount = 0;
};
