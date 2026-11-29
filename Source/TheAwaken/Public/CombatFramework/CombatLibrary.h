#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GameplayTagContainer.h"
#include "CombatFramework/00Enums/E_CombatFramework.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatLibrary.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenCombat, Log, All);   // Doc B22 assigns this category to Doc R03

class AActor;
class APlayerState;
class UCombatComponent;
class UDA_CombatTuning;
class UDA_HitZoneMultipliers;
class UDataTable;
class UGameplayMessageSubsystem;
struct FHitResult;

// Doc R03 entry points for the other frameworks. Everything that changes state is server only.
UCLASS()
class THEAWAKEN_API UCombatLibrary : public UBlueprintFunctionLibrary{
    GENERATED_BODY()

public:
    // ---- data. A missing asset falls back to the built-in defaults and logs one Warning (Doc00 2.7) ----
    static const UDA_CombatTuning* getTuning();
    static const UDA_HitZoneMultipliers* getHitZones();
    static const UDataTable* getDamageTypeTable();
    // True when DT_DamageTypes has a row for the tag. Used by the data check.
    static bool hasDamageTypeRow(const FGameplayTag& damageTypeTag);
    // Never fails: a tag with no row answers the default row (BodyAndEnvironment) and logs one Error per tag.
    static FS_DamageTypeRow getDamageTypeRow(const FGameplayTag& damageTypeTag);

    // ---- damage ----
    // R03 3.7. The one entry for every damage source: weapons, falls, debris, survival drains, traps. Server only.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Combat")
    static FS_DamageResult applyDamage(AActor* victim, const FS_DamageEvent& damageEvent);

    // R03 3.2: a bomb. Every character in the radius goes through the normal damage order as DamageType.Explosion (flat damage, no falloff: PROPOSED).
    // Returns how many targets took the hit. Damage to building pieces goes to Doc B01 (not built).
    static int32 applyExplosion(const UObject* worldContext, const FVector& center, float radius, float damage, AActor* instigator, FName weaponItemId);

    // R03 3.10. Called by Doc B02 for a player: at the end of the bleed-out in co-op, at once in single-player.
    UFUNCTION(BlueprintCallable, Category = "Awaken|Combat")
    static void confirmDeath(AActor* victim, AActor* instigator, FGameplayTag damageTypeTag);

    // ---- helpers ----
    // The Combat component of a pawn, or of the pawn of a PlayerState. Null for anything that is not a character.
    static UCombatComponent* findCombat(AActor* actor);
    // The PlayerState of a pawn, a controller or a PlayerState. Null for an NPC.
    static APlayerState* getPlayerState(const AActor* actor);
    static bool isPlayerActor(const AActor* actor);
    // The bone a hit landed on: the one the trace reported, or else the bone nearest to the impact point.
    static FName findHitBone(const AActor* victim, const FHitResult& hit);
    static UGameplayMessageSubsystem* getMessages(const UObject* worldContext);
    // Raises one event on the cosmetic channel (Doc B21). ownerActor is exempt from the distance limit (the victim of a hit).
    static void raiseCosmetic(const UObject* worldContext, const FGameplayTag& eventTag, const FVector& location, AActor* instigator, float magnitude, AActor* ownerActor);
};
