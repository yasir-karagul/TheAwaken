#include "CombatFramework/CombatComponent.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/CombatMath.h"
#include "CombatFramework/CombatServices.h"
#include "CombatFramework/DA_CombatTuning.h"
#include "CombatFramework/DA_HitZoneMultipliers.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "AbilityActionFramework/AbilityLibrary.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "EquipmentFramework/UBFL_Equipment.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "StatsFramework/02Tags/T_StatsFramework.h"
#include "AbilitySystemComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

namespace{

    // The effect carries its DamageType.* among its asset tags. Returns the first one, or an empty tag.
    FGameplayTag pickDamageTag(const FGameplayTagContainer& tags){
        const FGameplayTag root = FGameplayTag::RequestGameplayTag(FName(TEXT("DamageType")), false);
        if(root.IsValid()){
            for(const FGameplayTag& tag : tags){
                if(tag.MatchesTag(root)){
                    return tag;
                }
            }
        }
        return FGameplayTag();
    }
}

// R03 3.7 step 1. Refuses before anything is spent: no armor wear, no durability, no event.
bool UCombatComponent::isTargetProtected(const UAbilitySystemComponent& asc, const UAS_CoreVitals& vitals, const FS_DamageEvent& damageEvent, FName& reason) const{
    if(vitals.getCurrentHP() <= 0.0f){
        reason = FName(TEXT("AlreadyDead"));
        return true;
    }
    // Downed, Restrained, Arriving and a scene lock all carry Player.State.Incapacitated (R03 3.7).
    if(asc.HasMatchingGameplayTag(T_Player_State_Incapacitated)){
        reason = FName(TEXT("Incapacitated"));
        return true;
    }
    // No exceptions: no source damages a player in a dialogue (R03 3.7).
    if(asc.HasMatchingGameplayTag(T_Dialogue_State_Active)){
        reason = FName(TEXT("DialogueActive"));
        return true;
    }
    // The dev God flag. Refusing here, before the write, keeps Combat from announcing damage that Stats would then ignore.
    if(asc.HasMatchingGameplayTag(T_Stats_Dev_God)){
        reason = FName(TEXT("DevGod"));
        return true;
    }
    if(UCombatLibrary::isPlayerActor(damageEvent.instigator)){
        const UCombatServices* services = UCombatServices::get(this);
        if(services != nullptr && services->isFriendlyNpc(GetOwner())){
            reason = FName(TEXT("FriendlyNpc"));
            return true;
        }
    }
    return false;
}

// R03 3.7: the damage order. The caller is the one entry every source goes through.
FS_DamageResult UCombatComponent::applyDamage(const FS_DamageEvent& damageEvent){
    FS_DamageResult result;
    auto refuse = [&result](const FGameplayTag& reason){
        result.isRefused = true;
        result.failReason = reason;
        return result;
    };

    AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority()){
        return refuse(T_Combat_FailReason_NotServer.GetTag());
    }
    UAbilitySystemComponent* asc = UStatsLibrary::getAbilitySystem(owner);
    const UAS_CoreVitals* vitals = asc != nullptr ? asc->GetSet<UAS_CoreVitals>() : nullptr;
    if(asc == nullptr || vitals == nullptr || !damageEvent.damageTypeTag.IsValid() || damageEvent.amountBefore < 0.0f){
        UE_LOG(LogAwakenCombat, Warning, TEXT("[%s][%s] damage refused: no vitals, no damage type or a negative amount"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner));
        return refuse(T_Combat_FailReason_InvalidRequest.GetTag());
    }

    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    const FS_DamageTypeRow row = UCombatLibrary::getDamageTypeRow(damageEvent.damageTypeTag);
    const bool isAttack = row.group == E_DamageGroup::Attack;

    FS_DamageEvent working = damageEvent;
    working.victim = owner;
    result.healthBefore = vitals->getCurrentHP();
    result.healthAfter = result.healthBefore;

    // ---- Step 1: refuse ----
    FName protectedReason;
    if(isTargetProtected(*asc, *vitals, working, protectedReason)){
        UE_LOG(LogAwakenCombat, Verbose, TEXT("[%s][%s] damage refused at step 1: %s"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner), *protectedReason.ToString());
        return refuse(T_Combat_FailReason_TargetProtected.GetTag());
    }

    // The direct instigator decides step 5 and is what the events carry. R03 3.10: damage with none of its own may still be CREDITED to the most
    // recent enemy inside the window, so that enemy goes into the health write (and from there into onHealthDepleted), but not into step 5.
    const double now = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : 0.0;
    AActor* instigator = working.instigator;
    AActor* attributedInstigator = instigator;
    if(attributedInstigator == nullptr && row.inheritsEnemyInstigator && lastEnemyInstigator.IsValid() && now - lastEnemyHitTime <= tuning->attributionWindowSeconds){
        attributedInstigator = lastEnemyInstigator.Get();
    }

    // ---- Step 2: dodge. Attack damage only. The hit still reached the order, so it is not refused ----
    if(isAttack && asc->HasMatchingGameplayTag(T_Action_State_DodgeInvulnerable)){
        result.isDodged = true;
        UE_LOG(LogAwakenCombat, Verbose, TEXT("[%s][%s] hit dodged: %s from %s"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner), *working.damageTypeTag.ToString(), *GetNameSafe(instigator));
        return result;
    }

    // ---- Hit zone (R03 3.13): after step 2, before step 3. A bone with no entry, and every non-attack hit, is Torso x1 ----
    float damage = working.amountBefore;
    if(isAttack){
        const UDA_HitZoneMultipliers* zones = UCombatLibrary::getHitZones();
        // The victim's mesh lets a finger, twist or corrective bone take the zone of the arm or leg it belongs to.
        const ACharacter* victimCharacter = Cast<ACharacter>(owner);
        const USkeletalMeshComponent* victimMesh = victimCharacter != nullptr ? victimCharacter->GetMesh() : nullptr;
        // Doc B12 (guide problem 17): the victim's profile hitZoneMap first; R03's shared table for players and profiles with no map.
        E_HitZone zone = E_HitZone::Torso;
        if(!UAINPCLibrary::findHitZoneFor(owner, working.hitBone, victimMesh, zone)){
            zone = zones->getZoneForBone(working.hitBone, victimMesh);
        }
        damage = CombatMath::applyZone(damage, zones->getMultiplier(zone));
    }

    // ---- Step 3: block. Attack damage only, and only from inside the front arc ----
    if(isAttack && UAbilityLibrary::isBlocking(owner) && CombatMath::isInsideFrontArc(owner->GetActorForwardVector(), working.hitDirection, tuning->blockArcHalfAngleDegrees)){
        damage = CombatMath::applyBlock(damage, tuning->blockMitigationFraction);
        working.isBlocked = true;
        result.isBlocked = true;
    }

    // ---- Step 4: the weapon's arithmetic and the minimum. Attack damage only. A full block (damage 0) skips it ----
    if(isAttack && damage > 0.0f){
        const float damageBeforeArmor = damage;
        const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
        const UDA_ItemDefinition* weapon = (catalog != nullptr && !working.weaponItemId.IsNone()) ? catalog->getDefinition(working.weaponItemId) : nullptr;
        const float penetration = weapon != nullptr ? weapon->armorPenetrationPercent : 0.0f;
        APlayerState* victimPlayer = UCombatLibrary::getPlayerState(owner);
        if(victimPlayer != nullptr){
            // A player target: clothes protection first, then armor, and both wear (Doc R05 E5). Equipment returns what reaches health.
            damage = UBFL_Equipment::applyAttackToGear(victimPlayer, damage, penetration).damageToHealth;
        }else{
            // An NPC target: its armor is the aggregated armor attribute that Stats set from the profile.
            damage = CombatMath::applyWeaponArithmetic(damage, vitals->getAggregatedArmor(), penetration);
        }
        damage = CombatMath::applyMinimumAttackDamage(damageBeforeArmor, damage, tuning->minimumAttackDamage);
    }

    // ---- Step 5: difficulty. Only an enemy source is scaled ----
    const UCombatServices* services = UCombatServices::get(this);
    if(instigator != nullptr && services != nullptr && services->isEnemy(instigator)){
        damage *= UDifficultySubsystem::getEnemyDamageMultiplier(this);
        lastEnemyInstigator = instigator;
        lastEnemyHitTime = now;
    }

    // ---- Step 6 to 8: write health. Stats applies the floor (7) and calls onHealthDepleted (8) from the same write ----
    working.amount = damage;
    isResolvingDamage = true;
    hasPendingDepletion = false;
    if(damage > 0.0f){
        UStatsLibrary::modifyHP(owner, -damage, working.damageTypeTag, attributedInstigator);
    }
    isResolvingDamage = false;
    result.healthAfter = vitals->getCurrentHP();
    result.amountApplied = FMath::Max(0.0f, result.healthBefore - result.healthAfter);
    result.isDepleted = hasPendingDepletion;
    UE_LOG(LogAwakenCombat, Verbose, TEXT("[%s][%s] damage %s: %.2f (asked %.2f) from %s, bone %s, health %.2f -> %.2f, blocked=%d"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner),
        *working.damageTypeTag.ToString(), damage, working.amountBefore, *GetNameSafe(instigator), *working.hitBone.ToString(), result.healthBefore, result.healthAfter, working.isBlocked);

    // ---- Step 9: events. Combat.DamageApplied first, then Combat.HPDepleted if health reached zero ----
    if(damage > 0.0f || working.isBlocked){
        UGameplayMessageSubsystem* messages = UCombatLibrary::getMessages(this);
        if(messages != nullptr){
            messages->BroadcastMessage(T_Combat_DamageApplied, working);
            UE_LOG(LogAwakenCombat, Verbose, TEXT("[%s][%s] Combat.DamageApplied sent"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner));
        }
        // The victim of a hit is exempt from the distance limit of the cosmetic channel (R03 7, Doc B21 owner exemption).
        // DT_DamageTypes decides per damage type whether it raises the event at all (a ticking drain should not shake the camera).
        if(row.raisesHitEvent){
            UCombatLibrary::raiseCosmetic(this, T_Cosmetic_Event_Combat_Hit.GetTag(), working.hitLocation, instigator, damage, owner);
        }
        raiseBloodSplash(working);
    }
    if(hasPendingDepletion){
        dispatchDepletion();
    }
    return result;
}

// R03 3.10 and 3.7 step 8. Stats calls this once, when health reaches zero.
void UCombatComponent::onHealthDepleted(const FGameplayEffectContextHandle& context, const FGameplayTagContainer& damageTags){
    lethalInstigator = context.GetOriginalInstigator();
    lethalDamageType = pickDamageTag(damageTags);
    hasPendingDepletion = true;
    // Inside applyDamage the events are sent in order afterwards. Outside it (a periodic effect such as poison) nothing waits, so send now.
    if(!isResolvingDamage){
        dispatchDepletion();
    }
}

void UCombatComponent::dispatchDepletion(){
    hasPendingDepletion = false;
    AActor* owner = GetOwner();
    AActor* instigator = lethalInstigator.Get();

    FS_HPDepletedMessage message;
    message.victim = owner;
    message.instigator = instigator;
    message.damageTypeTag = lethalDamageType;
    UGameplayMessageSubsystem* messages = UCombatLibrary::getMessages(this);
    if(messages != nullptr){
        messages->BroadcastMessage(T_Combat_HPDepleted, message);
    }
    UE_LOG(LogAwakenCombat, Log, TEXT("[%s][%s] health depleted by %s (%s)"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner), *GetNameSafe(instigator), *lethalDamageType.ToString());

    // An enemy or any NPC dies at once. A player waits for Doc B02, which calls confirmDeath (R03 3.10).
    if(!UCombatLibrary::isPlayerActor(owner)){
        confirmDeath(owner, instigator, lethalDamageType);
    }
}

void UCombatComponent::confirmDeath(AActor* victim, AActor* instigator, const FGameplayTag& damageTypeTag){
    AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority()){
        return;
    }
    if(victim != owner){
        UE_LOG(LogAwakenCombat, Warning, TEXT("confirmDeath: victim %s is not the owner %s of this component"), *GetNameSafe(victim), *GetNameSafe(owner));
        return;
    }
    if(deathConfirmed){
        UE_LOG(LogAwakenCombat, Verbose, TEXT("[%s][%s] death already confirmed"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner));
        return;
    }
    deathConfirmed = true;

    // For a periodic effect the source is the one recorded at the lethal write (R03 3.10).
    AActor* source = instigator != nullptr ? instigator : lethalInstigator.Get();
    FS_DeathMessage message;
    message.instigator = source;
    message.victim = owner;
    message.damageTypeTag = damageTypeTag.IsValid() ? damageTypeTag : lethalDamageType;
    UGameplayMessageSubsystem* messages = UCombatLibrary::getMessages(this);
    if(messages != nullptr){
        messages->BroadcastMessage(T_Combat_Death, message);
    }
    UCombatLibrary::raiseCosmetic(this, T_Cosmetic_Event_Combat_Death.GetTag(), owner->GetActorLocation(), source, 1.0f, owner);
    UE_LOG(LogAwakenCombat, Log, TEXT("[%s][%s] death confirmed (%s)"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner), *message.damageTypeTag.ToString());
}

// R03 3.12: a hit between a player and an enemy, at short range, can splash blood on the player.
void UCombatComponent::raiseBloodSplash(const FS_DamageEvent& damageEvent){
    if(damageEvent.amount <= 0.0f || UCombatLibrary::getDamageTypeRow(damageEvent.damageTypeTag).group != E_DamageGroup::Attack){
        return;
    }
    AActor* victim = damageEvent.victim;
    AActor* attacker = damageEvent.instigator;
    if(victim == nullptr || attacker == nullptr){
        return;
    }
    const bool victimIsPlayer = UCombatLibrary::isPlayerActor(victim);
    const bool attackerIsPlayer = UCombatLibrary::isPlayerActor(attacker);
    const UCombatServices* services = UCombatServices::get(this);

    AActor* splashed = nullptr;
    if(attackerIsPlayer && !victimIsPlayer){
        splashed = attacker;
    }else if(victimIsPlayer && !attackerIsPlayer && services != nullptr && services->isEnemy(attacker)){
        splashed = victim;
    }
    if(splashed == nullptr){
        return;
    }
    const UDA_CombatTuning* tuning = UCombatLibrary::getTuning();
    if(FVector::Dist(attacker->GetActorLocation(), victim->GetActorLocation()) > tuning->bloodSplashMaxDistance){
        return;
    }
    const float amount = CombatMath::getBloodAmount(tuning->defaultBloodSplashFactor, damageEvent.amount);
    if(amount <= 0.0f){
        return;
    }
    FS_BloodSplashedMessage message;
    message.player = splashed;
    message.amount = amount;
    UGameplayMessageSubsystem* messages = UCombatLibrary::getMessages(this);
    if(messages != nullptr){
        messages->BroadcastMessage(T_Combat_BloodSplashed, message);
    }
    UCombatLibrary::raiseCosmetic(this, T_Cosmetic_Event_Combat_Blood.GetTag(), damageEvent.hitLocation, attacker, amount, splashed);
}

// R03 3.5: the weapon broke. The message is local to the owning player (UI, Audio); everyone near hears it through the cosmetic channel.
void UCombatComponent::raiseWeaponBroke(FName itemId, const FGuid& instanceId){
    AActor* owner = GetOwner();
    UE_LOG(LogAwakenCombat, Log, TEXT("[%s][%s] weapon broke: %s"), *UStatsLibrary::getRoleName(this), *UStatsLibrary::getPlayerId(owner), *itemId.ToString());
    UCombatLibrary::raiseCosmetic(this, T_Cosmetic_Event_Combat_WeaponBroke.GetTag(), owner->GetActorLocation(), owner, 1.0f, owner);
    if(isLocallyControlledPawn()){
        FS_WeaponBrokeMessage message;
        message.owner = owner;
        message.itemId = itemId;
        message.instanceId = instanceId;
        UGameplayMessageSubsystem* messages = UCombatLibrary::getMessages(this);
        if(messages != nullptr){
            messages->BroadcastMessage(T_Combat_WeaponBroke, message);
        }
    }else{
        clientWeaponBroke(itemId, instanceId);
    }
}

void UCombatComponent::clientWeaponBroke_Implementation(FName itemId, FGuid instanceId){
    UE_LOG(LogAwakenCombat, Log, TEXT("[%s] weapon broke (local message to the owning player): %s"), *UStatsLibrary::getRoleName(this), *itemId.ToString());
    FS_WeaponBrokeMessage message;
    message.owner = GetOwner();
    message.itemId = itemId;
    message.instanceId = instanceId;
    UGameplayMessageSubsystem* messages = UCombatLibrary::getMessages(this);
    if(messages != nullptr){
        messages->BroadcastMessage(T_Combat_WeaponBroke, message);
    }
}
