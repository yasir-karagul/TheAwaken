#include "CombatFramework/AwakenProjectile.h"
#include "CombatFramework/CombatComponent.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/UCombatSettings.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"

AAwakenProjectile::AAwakenProjectile(){
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    SetReplicateMovement(true);
    visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
    // A static mesh component is Static by default, and a Static root cannot be moved or given a new mesh after BeginPlay.
    // The host moves this actor every tick and applyVisual sets the mesh at runtime, so it must be Movable.
    visual->SetMobility(EComponentMobility::Movable);
    visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetRootComponent(visual);
}

AAwakenProjectile* AAwakenProjectile::spawn(UWorld* world, const FS_ProjectileSetup& newSetup){
    if(world == nullptr || newSetup.speed <= 0.0f || newSetup.longestRange <= 0.0f){
        UE_LOG(LogAwakenCombat, Warning, TEXT("projectile not spawned: no speed or no range in the data"));
        return nullptr;
    }
    // An optional Blueprint child (a mesh, a trail) from the settings; otherwise the C++ class.
    TSubclassOf<AAwakenProjectile> projectileClass = AAwakenProjectile::StaticClass();
    const UCombatSettings* settings = UCombatSettings::get();
    if(settings != nullptr && !settings->projectileClass.IsNull()){
        UClass* loaded = settings->projectileClass.LoadSynchronous();
        if(loaded != nullptr){
            projectileClass = loaded;
        }
    }
    const FTransform transform(newSetup.direction.Rotation(), newSetup.location);
    AAwakenProjectile* projectile = world->SpawnActorDeferred<AAwakenProjectile>(projectileClass, transform, newSetup.shooter.Get(), nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(projectile == nullptr){
        return nullptr;
    }
    projectile->setup = newSetup;
    projectile->velocity = newSetup.direction.GetSafeNormal() * newSetup.speed;
    projectile->ammoItemId = newSetup.ammoItemId;
    // Set before the spawn finishes. A bullet never replicates (3.4a).
    projectile->SetReplicates(!newSetup.isBullet);
    projectile->FinishSpawning(transform);
    return projectile;
}

void AAwakenProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AAwakenProjectile, ammoItemId);
}

void AAwakenProjectile::BeginPlay(){
    Super::BeginPlay();
    // Only the host moves it. A client sees the replicated movement.
    SetActorTickEnabled(HasAuthority());
    if(HasAuthority() && setup.speed > 0.0f){
        // A safety net: it can never outlive the time it needs to cover its range.
        SetLifeSpan(setup.longestRange / setup.speed + 5.0f);
    }
    applyVisual();
}

void AAwakenProjectile::OnRep_ammoItemId(){
    applyVisual();
}

void AAwakenProjectile::applyVisual(){
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    const UDA_ItemDefinition* ammo = (catalog != nullptr && !ammoItemId.IsNone()) ? catalog->getDefinition(ammoItemId) : nullptr;
    if(ammo == nullptr || visual == nullptr){
        return;
    }
    UStaticMesh* mesh = ammo->worldMesh.LoadSynchronous();
    if(mesh != nullptr){
        visual->SetStaticMesh(mesh);
    }
}

void AAwakenProjectile::Tick(float deltaTime){
    Super::Tick(deltaTime);
    if(HasAuthority() && !isFinished){
        stepFlight(deltaTime);
    }
}

void AAwakenProjectile::stepFlight(float deltaTime){
    UWorld* world = GetWorld();
    if(world == nullptr){
        return;
    }
    const float remaining = setup.longestRange - travelled;
    if(remaining <= 0.0f){
        isFinished = true;
        Destroy();
        return;
    }
    const FVector start = GetActorLocation();
    velocity.Z -= setup.gravity * deltaTime;
    FVector end = start + velocity * deltaTime;
    float stepLength = FVector::Dist(start, end);
    if(stepLength > remaining){
        end = start + velocity.GetSafeNormal() * remaining;
        stepLength = remaining;
    }

    FCollisionQueryParams params(SCENE_QUERY_STAT(CombatProjectile), false, this);
    params.AddIgnoredActor(setup.shooter.Get());
    FCollisionObjectQueryParams objects;
    objects.AddObjectTypesToQuery(ECC_Pawn);
    objects.AddObjectTypesToQuery(ECC_WorldStatic);
    objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    objects.AddObjectTypesToQuery(ECC_PhysicsBody);

    // R03 3.4a: the step sweeps from the previous position to the new one.
    FHitResult hit;
    if(world->SweepSingleByObjectType(hit, start, end, FQuat::Identity, objects, FCollisionShape::MakeSphere(setup.hitRadius), params)){
        SetActorLocation(hit.Location);
        impact(hit);
        return;
    }
    SetActorLocation(end);
    SetActorRotation(velocity.Rotation());
    travelled += stepLength;
}

void AAwakenProjectile::impact(const FHitResult& hit){
    if(isFinished){
        return;
    }
    isFinished = true;
    AActor* hitActor = hit.GetActor();
    AActor* shooter = setup.shooter.Get();
    UCombatComponent* shooterCombat = UCombatLibrary::findCombat(shooter);

    FS_DamageEvent damageEvent;
    damageEvent.instigator = shooter;
    damageEvent.victim = hitActor;
    damageEvent.amountBefore = setup.damage;
    damageEvent.damageTypeTag = T_DamageType_Projectile.GetTag();
    damageEvent.weaponItemId = setup.weaponItemId;
    damageEvent.hitLocation = hit.ImpactPoint;
    damageEvent.hitDirection = velocity.GetSafeNormal();
    damageEvent.hitBone = UCombatLibrary::findHitBone(hitActor, hit);

    if(hitActor != nullptr && UCombatLibrary::findCombat(hitActor) != nullptr){
        const FS_DamageResult result = UCombatLibrary::applyDamage(hitActor, damageEvent);
        // The weapon wears when the hit reached the damage order (R03 3.5). The shooter may have changed weapon since: the instance id still finds it.
        if(!result.isRefused && shooterCombat != nullptr){
            shooterCombat->applyDurabilityLoss(setup.weaponInstanceId, setup.weaponItemId);
        }
    }else if(hitActor != nullptr && shooterCombat != nullptr){
        shooterCombat->routeHitToObject(hitActor, damageEvent);
    }
    if(!setup.isBullet){
        dropArrow(hit.ImpactPoint);
    }
    Destroy();
}

// R03 3.4: an arrow that landed drops as a loose arrow, unless the data break chance took it. A bullet is never retrieved.
void AAwakenProjectile::dropArrow(const FVector& location){
    if(!HasAuthority() || setup.ammoItemId.IsNone() || FMath::FRand() < setup.breakChance){
        return;
    }
    APlayerState* shooterPlayer = UCombatLibrary::getPlayerState(setup.shooter.Get());
    UInventoryServices* services = UInventoryServices::get(this);
    if(shooterPlayer == nullptr || services == nullptr){
        return;
    }
    FS_InventoryEntry entry;
    entry.itemId = setup.ammoItemId;
    entry.totalQuantity = 1;
    services->spawnLooseItem(shooterPlayer, entry, location);
}
