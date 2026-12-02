#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CombatFramework/00Enums/E_CombatFramework.h"
#include "DA_HitZoneMultipliers.generated.h"

class USkeletalMeshComponent;

// Doc R03 3.13: the one shared table of zone multipliers (approved name DA_HitZoneMultipliers, Index A112).
// The same table applies to every target, enemies and players alike. Values are confirmed data: Head 2.0, Arm 0.75, Torso 1.0, Leg 1.0.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_HitZoneMultipliers : public UPrimaryDataAsset{
    GENERATED_BODY()
public:
    UDA_HitZoneMultipliers();

    // One row per zone.
    UPROPERTY(EditDefaultsOnly, Category = "Zones")
    TMap<E_HitZone, float> multipliers;

    // PROPOSED: the bone to zone table used for EVERY target until Doc B12 adds HitZoneMap to DA_NPCProfile and the player mesh gets its own table.
    // The defaults name the UE5 mannequin bones. A bone with no entry counts as Torso (3.13).
    UPROPERTY(EditDefaultsOnly, Category = "Zones")
    TMap<FName, E_HitZone> fallbackBoneZones;   // Doc B12: the table for players and for NPC profiles with no hitZoneMap (read after the profile's)

    float getMultiplier(E_HitZone zone) const;
    // With a mesh, a bone that has no entry takes the zone of its nearest ancestor that has one (a finger or a twist bone counts as its arm or leg).
    // Without a mesh, only the bone itself is looked up. No entry anywhere, or no bone, counts as Torso (3.13).
    E_HitZone getZoneForBone(FName bone, const USkeletalMeshComponent* mesh = nullptr) const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};
