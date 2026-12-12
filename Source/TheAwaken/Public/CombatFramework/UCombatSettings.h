#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UCombatSettings.generated.h"

class UDA_CombatTuning;
class UDA_HitZoneMultipliers;
class UDataTable;
class UInputAction;
class AAwakenProjectile;

// Project Settings -> Game -> Awaken Combat. Points at the data of Doc R03 and at the attack input (Doc00 2.7: numbers are data).
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Combat"))
class THEAWAKEN_API UCombatSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UCombatSettings();

    static const UCombatSettings* get(){
        return GetDefault<UCombatSettings>();
    }

    UPROPERTY(Config, EditAnywhere, Category = "Data")
    TSoftObjectPtr<UDA_CombatTuning> tuning;
    UPROPERTY(Config, EditAnywhere, Category = "Data")
    TSoftObjectPtr<UDA_HitZoneMultipliers> hitZones;
    // Row struct FS_DamageTypeRow. One row per DamageType.* tag; the row name is the full tag string.
    UPROPERTY(Config, EditAnywhere, Category = "Data")
    TSoftObjectPtr<UDataTable> damageTypeTable;

    // The press that swings a melee weapon or fires a firearm. A bow or crossbow is drawn by the WeaponCharge input of Doc R04 instead.
    UPROPERTY(Config, EditAnywhere, Category = "Input")
    TSoftObjectPtr<UInputAction> attackAction;

    // Optional Blueprint child of AAwakenProjectile (a mesh, a trail). Empty = the C++ class.
    UPROPERTY(Config, EditAnywhere, Category = "Projectiles")
    TSoftClassPtr<AAwakenProjectile> projectileClass;

    // D9 rule 1: finished projectiles kept for reuse, per class and per machine (host arrows and bullets, and the local arrow copies).
    // Past this number a finished one is destroyed. A starting value: about the arrows in the air at once in a big fight.
    UPROPERTY(Config, EditAnywhere, Category = "Projectiles", meta = (ClampMin = "0"))
    int32 projectilePoolSize = 32;
};
