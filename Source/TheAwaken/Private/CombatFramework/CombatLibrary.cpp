#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/CombatComponent.h"
#include "CombatFramework/DA_CombatTuning.h"
#include "CombatFramework/DA_HitZoneMultipliers.h"
#include "CombatFramework/UCombatSettings.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "StatsFramework/StatsLibrary.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"

DEFINE_LOG_CATEGORY(LogAwakenCombat);

const UDA_CombatTuning* UCombatLibrary::getTuning(){
    static bool warned = false;
    const UCombatSettings* settings = UCombatSettings::get();
    const UDA_CombatTuning* loaded = settings != nullptr ? settings->tuning.LoadSynchronous() : nullptr;
    if(loaded != nullptr){
        return loaded;
    }
    if(!warned){
        warned = true;
        UE_LOG(LogAwakenCombat, Warning, TEXT("No DA_CombatTuning is set in Project Settings -> Game -> Awaken Combat. The built-in defaults are used."));
    }
    return GetDefault<UDA_CombatTuning>();
}

const UDA_HitZoneMultipliers* UCombatLibrary::getHitZones(){
    static bool warned = false;
    const UCombatSettings* settings = UCombatSettings::get();
    const UDA_HitZoneMultipliers* loaded = settings != nullptr ? settings->hitZones.LoadSynchronous() : nullptr;
    if(loaded != nullptr){
        return loaded;
    }
    if(!warned){
        warned = true;
        UE_LOG(LogAwakenCombat, Warning, TEXT("No DA_HitZoneMultipliers is set in Project Settings -> Game -> Awaken Combat. The built-in defaults are used."));
    }
    return GetDefault<UDA_HitZoneMultipliers>();
}

const UDataTable* UCombatLibrary::getDamageTypeTable(){
    const UCombatSettings* settings = UCombatSettings::get();
    return settings != nullptr ? settings->damageTypeTable.LoadSynchronous() : nullptr;
}

namespace{
    // OPT-CMB-003: the rows are read into a tag-keyed map once per table, instead of building an FName from a string and searching the
    // table 2 to 3 times per hit. Rebuilt when the table object changes (and, in the editor, when its rows are edited).
    struct FDamageTypeCache{
        TWeakObjectPtr<const UDataTable> table;
        bool built = false;
        bool boundChange = false;
        TMap<FGameplayTag, FS_DamageTypeRow> rows;
    };

    FDamageTypeCache& damageTypeCache(){
        static FDamageTypeCache cache;
        return cache;
    }

    const TMap<FGameplayTag, FS_DamageTypeRow>& cachedDamageTypeRows(){
        FDamageTypeCache& cache = damageTypeCache();
        const UDataTable* table = UCombatLibrary::getDamageTypeTable();
        if(!cache.built || cache.table.Get() != table){
            cache.rows.Reset();
            cache.table = table;
            cache.built = true;
            cache.boundChange = false;
            if(table != nullptr){
                table->ForeachRow<FS_DamageTypeRow>(TEXT("DamageTypeCache"), [&cache](const FName& rowName, const FS_DamageTypeRow& row){
                    const FGameplayTag tag = FGameplayTag::RequestGameplayTag(rowName, false);
                    if(tag.IsValid()){
                        cache.rows.Add(tag, row);
                    }
                });
            }
        }
#if WITH_EDITOR
        if(table != nullptr && !cache.boundChange){
            const_cast<UDataTable*>(table)->OnDataTableChanged().AddLambda([](){
                damageTypeCache().built = false;
            });
            cache.boundChange = true;
        }
#endif
        return cache.rows;
    }

    // R03 3.9 fixes these three as attacks. A missing row must not quietly turn an attack into environment damage (SIM-COMBAT-001).
    bool isFixedAttackTag(const FGameplayTag& tag){
        return tag.MatchesTag(T_DamageType_Melee) || tag.MatchesTag(T_DamageType_Projectile) || tag.MatchesTag(T_DamageType_Explosion);
    }
}

bool UCombatLibrary::hasDamageTypeRow(const FGameplayTag& damageTypeTag){
    return damageTypeTag.IsValid() && cachedDamageTypeRows().Contains(damageTypeTag);
}

FS_DamageTypeRow UCombatLibrary::getDamageTypeRow(const FGameplayTag& damageTypeTag){
    static TSet<FGameplayTag> reported;
    if(const FS_DamageTypeRow* row = damageTypeTag.IsValid() ? cachedDamageTypeRows().Find(damageTypeTag) : nullptr){
        return *row;
    }
    FS_DamageTypeRow fallback;
    const bool fixedAttack = isFixedAttackTag(damageTypeTag);
    if(fixedAttack){
        fallback.group = E_DamageGroup::Attack;   // fail closed: the attack steps of the damage order still run
    }
    if(!reported.Contains(damageTypeTag)){
        reported.Add(damageTypeTag);
        if(fixedAttack){
            UE_LOG(LogAwakenCombat, Error, TEXT("DT_DamageTypes has no row for the attack tag '%s' (or the table is not set in Project Settings). It is treated as an attack."), *damageTypeTag.ToString());
#if !UE_BUILD_SHIPPING
            ensureMsgf(false, TEXT("DT_DamageTypes is missing the row for %s, which R03 3.9 fixes as an attack. See LogAwakenCombat."), *damageTypeTag.ToString());
#endif
        }else{
            UE_LOG(LogAwakenCombat, Error, TEXT("DT_DamageTypes has no row for '%s' (or the table is not set in Project Settings). It is treated as body and environment damage."), *damageTypeTag.ToString());
        }
    }
    return fallback;
}

FS_DamageResult UCombatLibrary::applyDamage(AActor* victim, const FS_DamageEvent& damageEvent){
    UCombatComponent* combat = findCombat(victim);
    if(combat == nullptr){
        FS_DamageResult result;
        result.isRefused = true;
        result.failReason = T_Combat_FailReason_InvalidRequest.GetTag();
        UE_LOG(LogAwakenCombat, Warning, TEXT("applyDamage refused: %s has no Combat component"), *GetNameSafe(victim));
        return result;
    }
    return combat->applyDamage(damageEvent);
}

int32 UCombatLibrary::applyExplosion(const UObject* worldContext, const FVector& center, float radius, float damage, AActor* instigator, FName weaponItemId){
    UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    if(world == nullptr || world->GetNetMode() == NM_Client || radius <= 0.0f){
        return 0;
    }
    FCollisionObjectQueryParams objects;
    objects.AddObjectTypesToQuery(ECC_Pawn);
    TArray<FOverlapResult> overlaps;
    world->OverlapMultiByObjectType(overlaps, center, FQuat::Identity, objects, FCollisionShape::MakeSphere(radius));

    TSet<AActor*> done;
    int32 hits = 0;
    for(const FOverlapResult& overlap : overlaps){
        AActor* target = overlap.GetActor();
        if(target == nullptr || done.Contains(target) || findCombat(target) == nullptr){
            continue;
        }
        done.Add(target);
        FS_DamageEvent damageEvent;
        damageEvent.instigator = instigator;
        damageEvent.victim = target;
        damageEvent.amountBefore = damage;
        damageEvent.damageTypeTag = T_DamageType_Explosion.GetTag();
        damageEvent.weaponItemId = weaponItemId;
        damageEvent.hitLocation = target->GetActorLocation();
        damageEvent.hitDirection = (target->GetActorLocation() - center).GetSafeNormal();
        if(!applyDamage(target, damageEvent).isRefused){
            hits++;
        }
    }
    return hits;
}

void UCombatLibrary::confirmDeath(AActor* victim, AActor* instigator, FGameplayTag damageTypeTag){
    UCombatComponent* combat = findCombat(victim);
    if(combat != nullptr){
        combat->confirmDeath(victim, instigator, damageTypeTag);
    }
}

UCombatComponent* UCombatLibrary::findCombat(AActor* actor){
    return UStatsLibrary::findCombatComponent(actor);
}

APlayerState* UCombatLibrary::getPlayerState(const AActor* actor){
    APlayerState* playerState = nullptr;
    if(const APlayerState* direct = Cast<APlayerState>(actor)){
        playerState = const_cast<APlayerState*>(direct);
    }else if(const APawn* pawn = Cast<APawn>(actor)){
        playerState = pawn->GetPlayerState();
    }else if(const AController* controller = Cast<AController>(actor)){
        playerState = controller->PlayerState;
    }
    // An AI controller can be given a PlayerState too (a bot). It is an NPC: it takes the NPC armor path and is not a player for blood or friendly fire.
    return (playerState != nullptr && !playerState->IsABot()) ? playerState : nullptr;
}

bool UCombatLibrary::isPlayerActor(const AActor* actor){
    return getPlayerState(actor) != nullptr;
}

FName UCombatLibrary::findHitBone(const AActor* victim, const FHitResult& hit){
    if(!hit.BoneName.IsNone()){
        return hit.BoneName;
    }
    const ACharacter* character = Cast<ACharacter>(victim);
    const USkeletalMeshComponent* mesh = character != nullptr ? character->GetMesh() : nullptr;
    // A character with no skeletal mesh asset (a bare capsule) has no bones: the hit counts as Torso.
    return (mesh != nullptr && mesh->GetNumBones() > 0) ? mesh->FindClosestBone(hit.ImpactPoint) : FName();
}

UGameplayMessageSubsystem* UCombatLibrary::getMessages(const UObject* worldContext){
    // Not UGameplayMessageSubsystem::Get(...): it asserts when the game instance is already gone (world teardown).
    const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
}

void UCombatLibrary::raiseCosmetic(const UObject* worldContext, const FGameplayTag& eventTag, const FVector& location, AActor* instigator, float magnitude, AActor* ownerActor){
    UCosmeticEventSubsystem* cosmetics = UCosmeticEventSubsystem::get(worldContext);
    if(cosmetics == nullptr){
        return;
    }
    FS_CosmeticEvent cosmeticEvent;
    cosmeticEvent.eventTag = eventTag;
    cosmeticEvent.location = location;
    cosmeticEvent.instigator = UCosmeticEventSubsystem::makeInstigatorId(instigator);
    cosmeticEvent.magnitude = magnitude;
    const APawn* ownerPawn = Cast<APawn>(ownerActor);
    cosmetics->raiseCosmeticEvent(cosmeticEvent, ownerPawn != nullptr ? ownerPawn->GetController() : nullptr);
}