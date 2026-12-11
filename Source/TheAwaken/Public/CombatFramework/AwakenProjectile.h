#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "AwakenProjectile.generated.h"

class UStaticMeshComponent;
struct FHitResult;

// Doc R03 3.4 and 3.4a: one arrow or one bullet in flight. The server moves it in steps and each step sweeps from the previous position to the new one,
// so a fast bullet cannot pass through a thin target. The hit goes through the same damage order as a melee hit (DamageType.Projectile).
// D9 (FIX-18): no projectile replicates. The host's arrow is the only one that hits; it is hidden, and every machine (the host's own player
// included) draws a local copy from the Cosmetic.Event.Combat.ArrowLaunched event (start point, velocity, gravity, ammo id). A bullet was
// already host-only: other players see and hear the shot through the cosmetic channel (3.4a).
UCLASS()
class THEAWAKEN_API AAwakenProjectile : public AActor{
    GENERATED_BODY()

public:
    AAwakenProjectile();

    // Server. Returns null when the data cannot make a flight (no speed or no range).
    static AAwakenProjectile* spawn(UWorld* world, const FS_ProjectileSetup& newSetup);
    // Any machine (D9). A visual copy of an arrow from its launch event: it flies the same path and vanishes on the first hit.
    static AAwakenProjectile* spawnCosmetic(UWorld* world, const struct FS_CosmeticEvent& event, AActor* shooter);

    virtual void BeginPlay() override;
    virtual void Tick(float deltaTime) override;

private:
    void stepFlight(float deltaTime);
    void impact(const FHitResult& hit);
    void dropArrow(const FVector& location);
    void applyVisual();
    void raiseLaunched() const;

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> visual;
    // The ammo item; its worldMesh is the visual.
    FName ammoItemId;

    FS_ProjectileSetup setup;
    FVector velocity = FVector::ZeroVector;
    float travelled = 0.0f;
    float flightSeconds = 0.0f;
    bool isFinished = false;
};
