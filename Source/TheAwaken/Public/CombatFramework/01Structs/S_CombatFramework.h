#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "CombatFramework/00Enums/E_CombatFramework.h"
#include "ItemInventoryFramework/00Enums/E_ItemInventoryFramework.h"
#include "S_CombatFramework.generated.h"

class AActor;

// Raised locally on the machine whose player started an attack, so Animation (Doc R07) can play the swing at once (R03 3.3).
// The delegate sits here and not in 04Delegates: UHT needs a UCLASS or USTRUCT in the same header (same decision as the Inventory framework).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_CombatAttackStarted, E_WeaponType, weaponType);

// R03 6. The payload of Combat.DamageApplied, and the input of the damage order (3.7).
// amountBefore is what the source asks for. The order fills amount (after mitigation) and isBlocked.
// hitBone is a PROPOSED addition to the spec struct: the zone of 3.13 is read from it. Non-attack damage leaves it empty.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DamageEvent{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    TObjectPtr<AActor> instigator = nullptr;
    UPROPERTY(BlueprintReadWrite)
    TObjectPtr<AActor> victim = nullptr;
    // After mitigation.
    UPROPERTY(BlueprintReadWrite)
    float amount = 0.0f;
    UPROPERTY(BlueprintReadWrite)
    float amountBefore = 0.0f;
    UPROPERTY(BlueprintReadWrite)
    FGameplayTag damageTypeTag;
    // The item id of the weapon (R03 "WeaponItem"). None for environment and survival damage.
    UPROPERTY(BlueprintReadWrite)
    FName weaponItemId;
    UPROPERTY(BlueprintReadWrite)
    FVector hitLocation = FVector::ZeroVector;
    // Unit vector from the attacker toward the victim. Zero when unknown (Block then does not apply: there is no front arc to test).
    UPROPERTY(BlueprintReadWrite)
    FVector hitDirection = FVector::ZeroVector;
    UPROPERTY(BlueprintReadWrite)
    FName hitBone;
    UPROPERTY(BlueprintReadWrite)
    bool isBlocked = false;
};

// R03 6 (PROPOSED). Sent by the owning client. claimedTargetIds is stored and logged only in version one:
// the host does its own sweep (3.3). An NPC's stable id is ABaseAICharacter::npcId (Doc R16 3.3).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_HitReport{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    FVector aimOrigin = FVector::ZeroVector;
    UPROPERTY(BlueprintReadWrite)
    FVector aimDirection = FVector::ForwardVector;
    UPROPERTY(BlueprintReadWrite)
    TArray<FGuid> claimedTargetIds;
    UPROPERTY(BlueprintReadWrite)
    double clientTime = 0.0;
};

// What applyDamage answers. isRefused is true only for step 1 or a malformed event. A dodged or blocked hit is NOT refused:
// it reached the damage order, so the weapon still wears (R03 3.5).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DamageResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    bool isRefused = false;
    UPROPERTY(BlueprintReadOnly)
    FGameplayTag failReason;
    UPROPERTY(BlueprintReadOnly)
    bool isDodged = false;
    UPROPERTY(BlueprintReadOnly)
    bool isBlocked = false;
    UPROPERTY(BlueprintReadOnly)
    bool isDepleted = false;
    UPROPERTY(BlueprintReadOnly)
    float amountApplied = 0.0f;
    UPROPERTY(BlueprintReadOnly)
    float healthBefore = 0.0f;
    UPROPERTY(BlueprintReadOnly)
    float healthAfter = 0.0f;
};

// ---- Message payloads (R03 7). Combat.DamageApplied carries FS_DamageEvent ----
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_HPDepletedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    TObjectPtr<AActor> victim = nullptr;
    UPROPERTY(BlueprintReadWrite)
    TObjectPtr<AActor> instigator = nullptr;
    UPROPERTY(BlueprintReadWrite)
    FGameplayTag damageTypeTag;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DeathMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    TObjectPtr<AActor> instigator = nullptr;
    UPROPERTY(BlueprintReadWrite)
    TObjectPtr<AActor> victim = nullptr;
    UPROPERTY(BlueprintReadWrite)
    FGameplayTag damageTypeTag;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_BloodSplashedMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    TObjectPtr<AActor> player = nullptr;
    UPROPERTY(BlueprintReadWrite)
    float amount = 0.0f;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_WeaponBrokeMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    TObjectPtr<AActor> owner = nullptr;
    UPROPERTY(BlueprintReadWrite)
    FName itemId;
    UPROPERTY(BlueprintReadWrite)
    FGuid instanceId;
};

// ---- Data ----

// One row of DT_DamageTypes. The row name is the full tag string, for example DamageType.Melee (same rule as DT_CosmeticEvents).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DamageTypeRow : public FTableRowBase{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    E_DamageGroup group = E_DamageGroup::BodyAndEnvironment;
    // 3.10: lethal damage with no direct instigator inherits the most recent enemy instigator inside the attribution window.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool inheritsEnemyInstigator = false;
    // PROPOSED column. R03 7 says Cosmetic.Event.Combat.Hit is raised "after damage is applied" and names no damage type, and the camera reacts to it.
    // true (the default) keeps that literal reading. Set false for a ticking drain (poison, starvation) so it does not shake the camera every tick.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool raisesHitEvent = true;
};

// ---- Runtime state ----

// The replicated draw state of a bow or crossbow (R03 3.4, 8). Progress is computed from the start time, never replicated per tick (Doc02 8).
USTRUCT()
struct THEAWAKEN_API FS_ChargeState{
    GENERATED_BODY()

    UPROPERTY()
    bool isCharging = false;
    UPROPERTY()
    double startServerTime = 0.0;
};

// A plain struct (not reflected): everything the server needs to fly one arrow or bullet (R03 3.4, 3.4a).
struct FS_ProjectileSetup{
    TWeakObjectPtr<AActor> shooter;
    FName weaponItemId;
    FGuid weaponInstanceId;
    FName ammoItemId;
    FVector location = FVector::ZeroVector;
    FVector direction = FVector::ForwardVector;
    float speed = 0.0f;
    // Downward acceleration in cm/s squared. 0 = a flat flight.
    float gravity = 0.0f;
    // 0 = no range limit (an arrow, D9): maxFlightSeconds ends the flight instead.
    float longestRange = 0.0f;
    float maxFlightSeconds = 0.0f;
    float hitRadius = 0.0f;
    float damage = 0.0f;
    float breakChance = 0.0f;
    bool isBullet = false;
    // D9: a local copy drawn from the launch event. It never hits, damages or drops anything.
    bool isCosmetic = false;
};
