#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DA_CombatTuning.generated.h"

// Doc R03 3.9 and 11: every number of the combat framework is data (Doc00 2.7). Every value below is a PLACEHOLDER to tune in testing.
// A missing asset is not fatal: the framework falls back to these defaults and logs one Warning (UCombatLibrary::getTuning).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_CombatTuning : public UPrimaryDataAsset{
    GENERATED_BODY()
public:
    // ---- Damage order (3.7, 3.9, 3.10) ----
    // The least an attack does after step 4. Not decided by the designer (PROPOSED DEFAULT); does not undo a dodge or a full block.
    UPROPERTY(EditDefaultsOnly, Category = "Damage", meta = (ClampMin = "0"))
    float minimumAttackDamage = 1.0f;
    // How long the most recent enemy instigator is remembered for damage with no instigator of its own (3.10).
    UPROPERTY(EditDefaultsOnly, Category = "Damage", meta = (ClampMin = "0"))
    float attributionWindowSeconds = 10.0f;

    // ---- Block (3.8). Block is an enemy ability in version one ----
    // 1 negates the hit, 0.75 lets a quarter through. The spec says "reduces or negates" and gives no number.
    UPROPERTY(EditDefaultsOnly, Category = "Block", meta = (ClampMin = "0", ClampMax = "1"))
    float blockMitigationFraction = 0.75f;
    // Block only works against attacks from inside this half angle in front of the holder (3.8: the angle is data).
    UPROPERTY(EditDefaultsOnly, Category = "Block", meta = (ClampMin = "0", ClampMax = "180"))
    float blockArcHalfAngleDegrees = 60.0f;

    // ---- Melee (3.2, 3.3) ----
    UPROPERTY(EditDefaultsOnly, Category = "Melee", meta = (ClampMin = "1"))
    float meleeReach = 200.0f;
    UPROPERTY(EditDefaultsOnly, Category = "Melee", meta = (ClampMin = "0", ClampMax = "360"))
    float meleeArcDegrees = 90.0f;
    UPROPERTY(EditDefaultsOnly, Category = "Melee", meta = (ClampMin = "1"))
    int32 meleeArcRays = 5;
    UPROPERTY(EditDefaultsOnly, Category = "Melee", meta = (ClampMin = "0"))
    float meleeSweepRadius = 15.0f;
    // One swing or shot takes baseSwingSeconds divided by the weapon's attackSpeed (PROPOSED reading of AttackSpeed).
    UPROPERTY(EditDefaultsOnly, Category = "Melee", meta = (ClampMin = "0.01"))
    float baseSwingSeconds = 0.8f;
    // The host accepts a request that arrives this share early, so network jitter never refuses an honest swing.
    UPROPERTY(EditDefaultsOnly, Category = "Melee", meta = (ClampMin = "0", ClampMax = "1"))
    float swingEarlyToleranceFraction = 0.2f;

    // ---- Bow and crossbow (3.4) ----
    // Time to full draw is baseFullDrawSeconds divided by attackSpeed (PROPOSED).
    UPROPERTY(EditDefaultsOnly, Category = "Bow", meta = (ClampMin = "0.01"))
    float baseFullDrawSeconds = 1.0f;
    // Damage at charge 0 as a share of full damage. Charge 1 does full damage.
    UPROPERTY(EditDefaultsOnly, Category = "Bow", meta = (ClampMin = "0", ClampMax = "1"))
    float minChargeDamageFraction = 0.25f;
    // Cone half angle at charge 0. Charge 1 is perfectly accurate.
    UPROPERTY(EditDefaultsOnly, Category = "Bow", meta = (ClampMin = "0"))
    float maxSpreadDegrees = 3.0f;
    UPROPERTY(EditDefaultsOnly, Category = "Bow", meta = (ClampMin = "0"))
    float arrowSpeed = 6000.0f;
    // Downward acceleration in cm/s squared.
    UPROPERTY(EditDefaultsOnly, Category = "Bow", meta = (ClampMin = "0"))
    float arrowGravity = 980.0f;
    // D9: an arrow has no range limit; it flies until it hits something or this time runs out (a safety net only).
    UPROPERTY(EditDefaultsOnly, Category = "Bow", meta = (ClampMin = "1"))
    float arrowMaxFlightSeconds = 600.0f;
    UPROPERTY(EditDefaultsOnly, Category = "Bow", meta = (ClampMin = "0"))
    float arrowHitRadius = 4.0f;
    // The data chance that an arrow that landed is gone instead of dropping as a loose arrow (3.4, Index A111).
    UPROPERTY(EditDefaultsOnly, Category = "Bow", meta = (ClampMin = "0", ClampMax = "1"))
    float arrowBreakChance = 0.10f;   // D9
    // D9: how long a broken arrow stays visible where it landed. Local only, never replicated, never picked up.
    UPROPERTY(EditDefaultsOnly, Category = "Bow", meta = (ClampMin = "0"))
    float brokenArrowLifetimeSeconds = 10.0f;

    // ---- Firearm (3.4a). Speed, drop and range are on the firearm item; these are the rest ----
    UPROPERTY(EditDefaultsOnly, Category = "Firearm", meta = (ClampMin = "0"))
    float bulletHitRadius = 5.0f;
    // How far in front of the aim origin a projectile starts.
    UPROPERTY(EditDefaultsOnly, Category = "Firearm", meta = (ClampMin = "0"))
    float muzzleOffset = 40.0f;
    UPROPERTY(EditDefaultsOnly, Category = "Firearm", meta = (ClampMin = "0"))
    float firearmNoiseLoudness = 1.0f;
    UPROPERTY(EditDefaultsOnly, Category = "Firearm", meta = (ClampMin = "0"))
    float recoilRecoverySpeed = 8.0f;

    // ---- Blood on the player (3.12) ----
    // BloodSplashFactor is meant to sit on the weapon or enemy definition. Neither has the field yet, so this default is used.
    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "0"))
    float defaultBloodSplashFactor = 0.1f;
    UPROPERTY(EditDefaultsOnly, Category = "Blood", meta = (ClampMin = "0"))
    float bloodSplashMaxDistance = 250.0f;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};
