#include "CombatFramework/AwakenProjectile.h"
#include "CombatFramework/ProjectilePoolSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CombatFramework/DA_CombatTuning.h"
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
    bReplicates = false;   // D9: launch data, not a replicated actor
    visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
    // A static mesh component is Static by default, and a Static root cannot be moved or given a new mesh after BeginPlay.
    // The host moves this actor every tick and applyVisual sets the mesh at runtime, so it must be Movable.
    visual->SetMobility(EComponentMobility::Movable);
    visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetRootComponent(visual);
}

AAwakenProjectile* AAwakenProjectile::spawn(UWorld* world, const FS_ProjectileSetup& newSetup){
    if(world == nullptr || newSetup.speed <= 0.0f || (newSetup.longestRange <= 0.0f && newSetup.maxFlightSeconds <= 0.0f)){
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
    AAwakenProjectile* projectile = acquireFromPool(world, projectileClass, transform, newSetup.shooter.Get());
    if(projectile == nullptr){
        return nullptr;
    }
    projectile->launch(newSetup, newSetup.direction.GetSafeNormal() * newSetup.speed);
    return projectile;
}

AAwakenProjectile* AAwakenProjectile::acquireFromPool(UWorld* world, TSubclassOf<AAwakenProjectile> projectileClass, const FTransform& transform, AActor* owner){
    // D9 rule 1: pooled. Without the pool (a world type it does not run in) a plain spawn.
    if(UProjectilePoolSubsystem* pool = UProjectilePoolSubsystem::get(world)){
        return pool->acquire(projectileClass, transform, owner);
    }
    FActorSpawnParameters parameters;
    parameters.Owner = owner;
    parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    return world->SpawnActor<AAwakenProjectile>(projectileClass, transform, parameters);
}

void AAwakenProjectile::launch(const FS_ProjectileSetup& newSetup, const FVector& launchVelocity){
    setup = newSetup;
    velocity = launchVelocity;
    ammoItemId = newSetup.ammoItemId;
    travelled = 0.0f;
    flightSeconds = 0.0f;
    isFinished = false;
    isLaunched = true;
    // A safety net: it can never outlive its range, or its flight time when it has no range limit.
    lifeSecondsLeft = setup.longestRange > 0.0f ? setup.longestRange / setup.speed + 5.0f : setup.maxFlightSeconds + 1.0f;
    // The host's real projectile, or a local cosmetic copy on any machine. Nothing else exists (D9).
    SetActorTickEnabled(HasAuthority() || setup.isCosmetic);
    if(!setup.isBullet && !setup.isCosmetic){
        // An arrow: the host's copy is never drawn. Every machine draws the copy made from the launch event.
        SetActorHiddenInGame(true);
        raiseLaunched();
    }else{
        applyVisual();
        SetActorHiddenInGame(false);
    }
    onLaunched();
}

void AAwakenProjectile::finish(){
    isFinished = true;
    isLaunched = false;
    if(UProjectilePoolSubsystem* pool = UProjectilePoolSubsystem::get(this)){
        pool->release(this);
        return;
    }
    Destroy();
}

void AAwakenProjectile::FellOutOfWorld(const UDamageType& damageType){
    finish();   // D9 rule 5: the kill height ends an arrow that fell out of the world
}

void AAwakenProjectile::raiseLaunched() const{
    UCosmeticEventSubsystem* cosmetic = UCosmeticEventSubsystem::get(this);
    if(cosmetic == nullptr){
        return;
    }
    FS_CosmeticEvent event;
    event.eventTag = T_Cosmetic_Event_Combat_ArrowLaunched.GetTag();
    event.location = setup.location;
    event.instigator = UCosmeticEventSubsystem::makeInstigatorId(setup.shooter.Get());
    event.magnitude = setup.gravity;
    event.detailId = setup.ammoItemId;
    event.detailVector = velocity;
    cosmetic->raiseCosmeticEvent(event);
}

AAwakenProjectile* AAwakenProjectile::spawnCosmetic(UWorld* world, const FS_CosmeticEvent& event, AActor* shooter){
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    const FVector launchVelocity = event.detailVector;
    if(world == nullptr || tuning == nullptr || launchVelocity.IsNearlyZero()){
        return nullptr;
    }
    FS_ProjectileSetup copy;
    copy.shooter = shooter;
    copy.ammoItemId = event.detailId;
    copy.location = event.location;
    copy.direction = launchVelocity.GetSafeNormal();
    copy.speed = launchVelocity.Size();
    copy.gravity = event.magnitude;
    copy.maxFlightSeconds = tuning->arrowMaxFlightSeconds;
    copy.hitRadius = tuning->arrowHitRadius;
    copy.isCosmetic = true;
    // Always the C++ class here: a Blueprint child may carry gameplay logic, and a copy must stay visual only.
    const FTransform transform(copy.direction.Rotation(), copy.location);
    AAwakenProjectile* projectile = acquireFromPool(world, AAwakenProjectile::StaticClass(), transform, nullptr);
    if(projectile == nullptr){
        return nullptr;
    }
    projectile->launch(copy, launchVelocity);
    return projectile;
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
    if((HasAuthority() || setup.isCosmetic) && isLaunched && !isFinished){
        stepFlight(deltaTime);
    }
}

void AAwakenProjectile::stepFlight(float deltaTime){
    UWorld* world = GetWorld();
    if(world == nullptr){
        return;
    }
    flightSeconds += deltaTime;
    lifeSecondsLeft -= deltaTime;
    if(lifeSecondsLeft <= 0.0f){
        finish();
        return;
    }
    const bool hasRange = setup.longestRange > 0.0f;
    const float remaining = hasRange ? setup.longestRange - travelled : TNumericLimits<float>::Max();
    if(remaining <= 0.0f || (!hasRange && flightSeconds > setup.maxFlightSeconds)){
        finish();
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
        if(setup.isCosmetic){
            // A copy only shows the flight. The host's arrow decides the hit, and what is left (a loose arrow, a broken one) comes from the host.
            finish();
            return;
        }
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
    finish();
}

// R03 3.4: an arrow that landed drops as a loose arrow, unless the data break chance took it. A bullet is never retrieved.
// D9: a broken arrow is shown for a short time on each machine from a cosmetic event; nothing replicates and nothing can be picked up.
void AAwakenProjectile::dropArrow(const FVector& location){
    if(!HasAuthority() || setup.ammoItemId.IsNone()){
        return;
    }
    if(FMath::FRand() < setup.breakChance){
        if(UCosmeticEventSubsystem* cosmetic = UCosmeticEventSubsystem::get(this)){
            FS_CosmeticEvent event;
            event.eventTag = T_Cosmetic_Event_Combat_ArrowBroken.GetTag();
            event.location = location;
            event.detailId = setup.ammoItemId;
            event.detailVector = velocity.GetSafeNormal() * 100.0f;
            event.detailYaw = velocity.Rotation().Yaw;
            cosmetic->raiseCosmeticEvent(event);
        }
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
