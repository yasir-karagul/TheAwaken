#include "CombatFramework/CombatComponent.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "CombatFramework/AwakenProjectile.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/CombatMath.h"
#include "CombatFramework/CombatServices.h"
#include "CombatFramework/DA_CombatTuning.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "CameraFramework/FirstPersonCameraComponent.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "StatsFramework/StatsLibrary.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

// ---------------- melee (R03 3.2, 3.3) ----------------

FGameplayTag UCombatComponent::requestAttack(const FS_HitReport& report){
    const AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority()){
        return T_Combat_FailReason_NotServer.GetTag();
    }
    const UDA_ItemDefinition* weapon = getResolvedWeapon();
    if(weapon == nullptr || weapon->weaponType != E_WeaponType::Melee){
        return T_Combat_FailReason_NotReady.GetTag();
    }
    FGameplayTag failReason;
    if(!canAttack(failReason)){
        return failReason;
    }
    const FGameplayTag aimFailure = validateAim(report);
    if(aimFailure.IsValid()){
        return aimFailure;
    }
    if(!consumeAttackWindow(*weapon)){
        return T_Combat_FailReason_NotReady.GetTag();
    }
    // R03 v1.4: other machines play the swing from this (the owner already played its own from onAttackStarted).
    UCombatLibrary::raiseCosmetic(this, T_Cosmetic_Event_Combat_Swing.GetTag(), report.aimOrigin, GetOwner(), 1.0f, GetOwner());
    FGuid instanceId;
    FS_ItemInstanceState state;
    getWieldedInstance(instanceId, state);
    sweepMelee(report.aimOrigin, report.aimDirection.GetSafeNormal(), *weapon, instanceId);
    return FGameplayTag();
}

// The host does its own sweep from the validated origin along the claimed direction: a fan of rays across the arc.
// claimedTargetIds is not used to decide anything in version one (see FS_HitReport).
void UCombatComponent::sweepMelee(const FVector& origin, const FVector& direction, const UDA_ItemDefinition& weapon, const FGuid& instanceId){
    UWorld* world = GetWorld();
    if(world == nullptr){
        return;
    }
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    const int32 rayCount = FMath::Max(1, tuning->meleeArcRays);

    FCollisionQueryParams params(SCENE_QUERY_STAT(CombatMelee), false, GetOwner());
    FCollisionObjectQueryParams objects;
    objects.AddObjectTypesToQuery(ECC_Pawn);
    objects.AddObjectTypesToQuery(ECC_WorldStatic);
    objects.AddObjectTypesToQuery(ECC_WorldDynamic);
    objects.AddObjectTypesToQuery(ECC_PhysicsBody);
    const FCollisionShape shape = FCollisionShape::MakeSphere(tuning->meleeSweepRadius);

    // One entry per character, the hit that is nearest to the attacker (a swing hits each target once).
    TMap<AActor*, FHitResult> victims;
    for(int32 index = 0; index < rayCount; index++){
        const float alpha = rayCount == 1 ? 0.0f : (static_cast<float>(index) / static_cast<float>(rayCount - 1)) - 0.5f;
        const FVector rayDirection = direction.RotateAngleAxis(alpha * tuning->meleeArcDegrees, FVector::UpVector);
        const FVector end = origin + rayDirection * tuning->meleeReach;

        TArray<FHitResult> hits;
        world->SweepMultiByObjectType(hits, origin, end, FQuat::Identity, objects, shape, params);
        hits.Sort([](const FHitResult& first, const FHitResult& second){
            return first.Distance < second.Distance;
        });
        for(const FHitResult& hit : hits){
            AActor* hitActor = hit.GetActor();
            if(hitActor == nullptr){
                continue;
            }
            if(UCombatLibrary::findCombat(hitActor) == nullptr){
                // Not a character: it blocks the ray (a clear line, R03 3.3). A building piece would take the hit here.
                FS_DamageEvent objectEvent;
                objectEvent.instigator = GetOwner();
                objectEvent.victim = hitActor;
                objectEvent.amountBefore = weapon.damage;
                objectEvent.damageTypeTag = T_DamageType_Melee.GetTag();
                objectEvent.weaponItemId = weapon.itemId;
                objectEvent.hitLocation = hit.ImpactPoint;
                objectEvent.hitDirection = rayDirection;   // Doc B08 HD18: the direction a felled tree falls
                routeHitToObject(hitActor, objectEvent);
                break;
            }
            // The capsule is nearest, but it carries no bone. A mesh body of the same actor does, so prefer that hit (R03 3.13: the bone hit by the sweep).
            FHitResult* known = victims.Find(hitActor);
            if(known == nullptr){
                victims.Add(hitActor, hit);
            }else if(known->BoneName.IsNone() && !hit.BoneName.IsNone()){
                *known = hit;
            }
        }
    }
    for(const TPair<AActor*, FHitResult>& pair : victims){
        strikeTarget(pair.Key, pair.Value, origin, weapon, instanceId);
    }
}

void UCombatComponent::strikeTarget(AActor* target, const FHitResult& hit, const FVector& origin, const UDA_ItemDefinition& weapon, const FGuid& instanceId){
    FS_DamageEvent damageEvent;
    damageEvent.instigator = GetOwner();
    damageEvent.victim = target;
    damageEvent.amountBefore = weapon.damage;
    damageEvent.damageTypeTag = T_DamageType_Melee.GetTag();
    damageEvent.weaponItemId = weapon.itemId;
    damageEvent.hitLocation = hit.ImpactPoint;
    damageEvent.hitDirection = (hit.ImpactPoint - origin).GetSafeNormal();
    damageEvent.hitBone = UCombatLibrary::findHitBone(target, hit);

    const FS_DamageResult result = UCombatLibrary::applyDamage(target, damageEvent);
    // R03 3.5: every hit that reached the damage order and was not refused at step 1 wears the weapon, dodged and blocked hits included.
    if(!result.isRefused){
        applyDurabilityLoss(instanceId, weapon.itemId);
        // Doc B12 (A87 item 82): a melee hit is a loud action, heard through the same seam as the firearm shot.
        if(const UCombatServices* services = UCombatServices::get(this)){
            services->reportNoise(damageEvent.hitLocation, 1.0f, T_Noise_Fight.GetTag(), GetOwner());
        }
    }
}

// R03 3.5. Also called by a projectile when it lands.
void UCombatComponent::applyDurabilityLoss(const FGuid& weaponInstanceId, FName weaponItemId){
    const AActor* owner = GetOwner();
    APlayerState* player = getPlayerState();
    if(owner == nullptr || !owner->HasAuthority() || player == nullptr || !weaponInstanceId.IsValid()){
        return;
    }
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    const UDA_ItemDefinition* weapon = catalog != nullptr ? catalog->getDefinition(weaponItemId) : nullptr;
    // The starter Axe is unbreakable and Unarmed has no instance: both are skipped by these two checks.
    if(weapon == nullptr || !weapon->hasDurability() || weapon->durabilityLossPerUse <= 0.0f){
        return;
    }
    const FS_InventoryResult result = UBFL_Inventory::applyDurabilityLoss(player, weaponInstanceId, weapon->durabilityLossPerUse);
    // quantity 1 means the weapon reached zero and was removed from the inventory (R01 3.5).
    if(result.succeeded() && result.quantity > 0){
        raiseWeaponBroke(weapon->itemId, weaponInstanceId);
    }
}

// ---------------- bow and crossbow (R03 3.4) ----------------

bool UCombatComponent::isProjectileDataValid(const UDA_ItemDefinition& weapon, bool isBullet) const{
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    if(isBullet){
        return weapon.bulletSpeed > 0.0f && weapon.bulletLongestRange > 0.0f;
    }
    return tuning->arrowSpeed > 0.0f && tuning->arrowMaxFlightSeconds > 0.0f;
}

void UCombatComponent::spawnProjectileFor(const FS_HitReport& report, const UDA_ItemDefinition& weapon, const FGuid& instanceId, float damage, float spreadDegrees, bool isBullet){
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    FVector direction = report.aimDirection.GetSafeNormal();
    if(spreadDegrees > 0.0f){
        direction = FMath::VRandCone(direction, FMath::DegreesToRadians(spreadDegrees));
    }
    FS_ProjectileSetup setup;
    setup.shooter = GetOwner();
    setup.weaponItemId = weapon.itemId;
    setup.weaponInstanceId = instanceId;
    setup.ammoItemId = weapon.ammoItemId;
    setup.location = report.aimOrigin + direction * tuning->muzzleOffset;
    setup.direction = direction;
    setup.damage = damage;
    setup.isBullet = isBullet;
    if(isBullet){
        setup.speed = weapon.bulletSpeed;
        setup.gravity = weapon.bulletDrop;
        setup.longestRange = weapon.bulletLongestRange;
        setup.hitRadius = tuning->bulletHitRadius;
        setup.breakChance = 1.0f;
    }else{
        setup.speed = tuning->arrowSpeed;
        setup.gravity = tuning->arrowGravity;
        setup.longestRange = 0.0f;   // D9: no range limit
        setup.maxFlightSeconds = tuning->arrowMaxFlightSeconds;
        setup.hitRadius = tuning->arrowHitRadius;
        setup.breakChance = tuning->arrowBreakChance;
    }
    AAwakenProjectile::spawn(GetWorld(), setup);
}

// The release is what fires. The charge value is the host's own (from the replicated start time), never the client's.
FGameplayTag UCombatComponent::requestReleaseCharge(const FS_HitReport& report){
    const AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority()){
        return T_Combat_FailReason_NotServer.GetTag();
    }
    if(!charge.isCharging){
        return T_Combat_FailReason_NotReady.GetTag();
    }
    // Read the charge, then end the draw whatever happens next: a refused release must not leave a draw hanging.
    const float fraction = getChargeFraction();
    clearCharge();

    const UDA_ItemDefinition* weapon = getResolvedWeapon();
    if(weapon == nullptr || (weapon->weaponType != E_WeaponType::Bow && weapon->weaponType != E_WeaponType::Crossbow)){
        return T_Combat_FailReason_NotReady.GetTag();
    }
    FGameplayTag failReason;
    if(!canAttack(failReason)){
        return failReason;
    }
    const FGameplayTag aimFailure = validateAim(report);
    if(aimFailure.IsValid()){
        return aimFailure;
    }
    APlayerState* player = getPlayerState();
    if(player == nullptr || !isProjectileDataValid(*weapon, false)){
        return T_Combat_FailReason_InvalidRequest.GetTag();
    }

    // All checks passed: now change state (Doc02 6). Spend the arrow, then fly it.
    FGuid instanceId;
    FS_ItemInstanceState state;
    const bool hasInstance = getWieldedInstance(instanceId, state);
    if(weapon->weaponType == E_WeaponType::Crossbow){
        if(!hasInstance || !state.isLoaded || !UBFL_Inventory::spendLoadedShot(player, instanceId).succeeded()){
            return T_Combat_FailReason_NotLoaded.GetTag();
        }
    }else{
        const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
        UInventoryData* personal = inventory != nullptr ? inventory->getPersonalInventory() : nullptr;
        if(personal == nullptr || weapon->ammoItemId.IsNone() || !personal->removeStack(weapon->ammoItemId, 1).succeeded()){
            return T_Combat_FailReason_NotLoaded.GetTag();
        }
    }
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    const float damage = CombatMath::getChargedDamage(weapon->damage, fraction, tuning->minChargeDamageFraction);
    const float spread = CombatMath::getSpreadHalfAngleDegrees(fraction, tuning->maxSpreadDegrees);
    spawnProjectileFor(report, *weapon, instanceId, damage, spread, false);
    return FGameplayTag();
}

// ---------------- firearm (R03 3.4a) ----------------

FGameplayTag UCombatComponent::requestFireShot(const FS_HitReport& report){
    const AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority()){
        return T_Combat_FailReason_NotServer.GetTag();
    }
    const UDA_ItemDefinition* weapon = getResolvedWeapon();
    if(weapon == nullptr || weapon->weaponType != E_WeaponType::Firearm){
        return T_Combat_FailReason_NotReady.GetTag();
    }
    FGameplayTag failReason;
    if(!canAttack(failReason)){
        return failReason;
    }
    const FGameplayTag aimFailure = validateAim(report);
    if(aimFailure.IsValid()){
        return aimFailure;
    }
    APlayerState* player = getPlayerState();
    FGuid instanceId;
    FS_ItemInstanceState state;
    if(player == nullptr || !getWieldedInstance(instanceId, state) || state.loadedRounds < 1){
        return T_Combat_FailReason_NotLoaded.GetTag();
    }
    if(!isProjectileDataValid(*weapon, true)){
        return T_Combat_FailReason_InvalidRequest.GetTag();
    }
    // The rate of fire is the same window as a melee swing (AttackSpeed). Look first, spend the round, and start the wait last,
    // so a refused spend never costs the player a window.
    if(!isAttackWindowOpen(*weapon)){
        return T_Combat_FailReason_NotReady.GetTag();
    }
    if(!UBFL_Inventory::spendLoadedShot(player, instanceId).succeeded()){
        return T_Combat_FailReason_NotLoaded.GetTag();
    }
    commitAttackWindow(*weapon);

    // A bullet flies along the aim with no spread in version one (spread is not in the weapon block of Doc R01).
    spawnProjectileFor(report, *weapon, instanceId, weapon->damage, 0.0f, true);

    // Recoil goes to the shooter's own camera. The camera exists only on that machine (Camera framework).
    clientShotFired(weapon->recoilPitch, weapon->recoilYaw);

    // The shot is heard: by players through the cosmetic channel, by NPCs through the hearing hook of Doc B12 (a seam, with a stub for now).
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    UCombatLibrary::raiseCosmetic(this, T_Cosmetic_Event_Combat_Shot.GetTag(), report.aimOrigin, GetOwner(), 1.0f, GetOwner());
    const UCombatServices* services = UCombatServices::get(this);
    if(services != nullptr){
        services->reportNoise(report.aimOrigin, tuning->firearmNoiseLoudness, T_Noise_Firearm.GetTag(), GetOwner());
    }
    return FGameplayTag();
}

void UCombatComponent::clientShotFired_Implementation(float recoilPitch, float recoilYaw){
    if(!isLocallyControlledPawn()){
        return;
    }
    UFirstPersonCameraComponent* camera = GetOwner()->FindComponentByClass<UFirstPersonCameraComponent>();
    if(camera != nullptr){
        camera->applyRecoil(FRotator(recoilPitch, recoilYaw, 0.0f), UCombatLibrary::getTuning()->recoilRecoverySpeed);
    }
}
