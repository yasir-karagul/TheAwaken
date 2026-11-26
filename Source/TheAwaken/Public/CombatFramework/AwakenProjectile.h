#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "AwakenProjectile.generated.h"

class UStaticMeshComponent;
struct FHitResult;

// Doc R03 3.4 and 3.4a: one arrow or one bullet in flight. The server moves it in steps and each step sweeps from the previous position to the new one,
// so a fast bullet cannot pass through a thin target. The hit goes through the same damage order as a melee hit (DamageType.Projectile).
// An arrow replicates so other players see it fly. A bullet does not: other players see and hear the shot through the cosmetic channel (3.4a).
UCLASS()
class THEAWAKEN_API AAwakenProjectile : public AActor{
    GENERATED_BODY()

public:
    AAwakenProjectile();

    // Server. Returns null when the data cannot make a flight (no speed or no range).
    static AAwakenProjectile* spawn(UWorld* world, const FS_ProjectileSetup& newSetup);

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;
    virtual void Tick(float deltaTime) override;

protected:
    UFUNCTION()
    void OnRep_ammoItemId();

private:
    void stepFlight(float deltaTime);
    void impact(const FHitResult& hit);
    void dropArrow(const FVector& location);
    void applyVisual();

    UPROPERTY()
    TObjectPtr<UStaticMeshComponent> visual;
    // The ammo item, replicated so a client can show its mesh (the mesh is the ammo item's worldMesh).
    UPROPERTY(ReplicatedUsing = OnRep_ammoItemId)
    FName ammoItemId;

    FS_ProjectileSetup setup;
    FVector velocity = FVector::ZeroVector;
    float travelled = 0.0f;
    bool isFinished = false;
};
