#pragma once

#include "CoreMinimal.h"
#include "CarryEncumbranceFramework/03Interfaces/BPI_ThrowImpactSink.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ItemInventoryFramework/03Interfaces/BPI_HealthService.h"
#include "CombatServices.generated.h"

class APlayerState;
class UDA_CombatTuning;
class UDA_HitZoneMultipliers;
class UDataTable;
class UInventoryServices;

// Doc R03 as a service provider, in the same pattern as UEquipmentServices:
//  - it REPLACES Doc R01's UStubHealthService, so a medicine heals through Stats and spoiled food hurts through the damage order (R01 3.2a, 3.9);
//  - it registers the two outgoing seams of Combat (faction and noise) with a stub each, unless Doc B12 registered first.
UCLASS()
class THEAWAKEN_API UCombatServices : public UGameInstanceSubsystem, public IBPI_HealthService, public IBPI_ThrowImpactSink{
    GENERATED_BODY()

public:
    // K18 (PROBLEMS_AND_ACTIONS row 32): Doc R03's real IBPI_ThrowImpactSink. A thrown item that hits goes through the normal damage
    // order as ATTACK damage (R03 3.9; DamageType.Projectile, a body in flight) with the thrower as instigator; a thrown weapon uses its
    // own damage (R03 3.2) and loses one use (R03 3.5). False = it broke and must not land.
    virtual bool applyThrowImpact_Implementation(AActor* target, AActor* thrower, FS_InventoryEntry& entry, float damage, FVector location) override;

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    static UCombatServices* get(const UObject* worldContext);

    // ---- IBPI_HealthService: the seam Doc R01 calls ----
    virtual void healPlayer_Implementation(APlayerState* player, float amount, FGameplayTag sourceTag) override;
    virtual void damagePlayer_Implementation(APlayerState* player, float amount, FGameplayTag damageTypeTag) override;

    // ---- facade over the outgoing seams (Query / Command) ----
    bool isFriendlyNpc(AActor* actor) const;
    bool isEnemy(AActor* actor) const;
    void reportNoise(const FVector& location, float loudness, const FGameplayTag& noiseTag, AActor* instigator) const;

private:
    UInventoryServices* getRegistry() const;

    // The three data assets are loaded once here and held, so the first hit of a session does not stall on a synchronous load,
    // and the garbage collector cannot drop an asset that only a soft reference in the settings points at (UCombatLibrary reads them through the settings).
    UPROPERTY()
    TObjectPtr<UDA_CombatTuning> tuningAsset;
    UPROPERTY()
    TObjectPtr<UDA_HitZoneMultipliers> hitZonesAsset;
    UPROPERTY()
    TObjectPtr<UDataTable> damageTypeTableAsset;
};
