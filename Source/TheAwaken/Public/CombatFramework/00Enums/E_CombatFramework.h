#pragma once

#include "CoreMinimal.h"
#include "E_CombatFramework.generated.h"

// Doc R03 3.9: the two groups of damage. Which group a DamageType.* tag belongs to is a column of DT_DamageTypes, not code.
// E_WeaponType is NOT declared here: Doc R01 already declares it in ItemInventoryFramework/00Enums/E_ItemInventoryFramework.h.
UENUM(BlueprintType)
enum class E_DamageGroup : uint8{
    Attack,
    BodyAndEnvironment
};

// Doc R03 3.13: the four hit zones. A bone with no entry counts as Torso.
UENUM(BlueprintType)
enum class E_HitZone : uint8{
    Head,
    Torso,
    Arm,
    Leg
};
