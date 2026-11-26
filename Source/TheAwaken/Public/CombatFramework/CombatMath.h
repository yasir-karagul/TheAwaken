#pragma once

#include "CoreMinimal.h"

// Doc R03: the pure arithmetic of the damage order and of the weapon actions. Numbers in, numbers out, no world, so Tier 1 tests can run it (Doc B22).
namespace CombatMath{
    // 3.13: the zone multiplier scales attack damage before Block and armor.
    THEAWAKEN_API float applyZone(float damage, float zoneMultiplier);

    // 3.8, step 3: the share of the hit that Block lets through. mitigationFraction 1 negates it.
    THEAWAKEN_API float applyBlock(float damage, float mitigationFraction);

    // 3.8: true when the attack comes from inside the holder's front arc. hitDirection runs from the attacker toward the holder.
    // An unknown direction (zero length) is never inside the arc.
    THEAWAKEN_API bool isInsideFrontArc(const FVector& holderForward, const FVector& hitDirection, float halfAngleDegrees);

    // 3.7: Damage minus (armor times (1 minus ArmorPenetrationPercent)), never below zero.
    THEAWAKEN_API float applyWeaponArithmetic(float damage, float armor, float armorPenetrationPercent);

    // 3.9: an attack that was not dodged or fully blocked does at least the minimum. A hit already at zero (dodged, fully blocked) stays zero.
    THEAWAKEN_API float applyMinimumAttackDamage(float damageBeforeArmor, float damageAfterArmor, float minimumAttackDamage);

    // 3.4: progress of a draw from 0 to 1.
    THEAWAKEN_API float getChargeFraction(double elapsedSeconds, float fullDrawSeconds);
    THEAWAKEN_API float getChargedDamage(float damage, float charge, float minChargeDamageFraction);
    THEAWAKEN_API float getSpreadHalfAngleDegrees(float charge, float maxSpreadDegrees);

    // 3.2: one swing or one shot takes this long. attackSpeed 0 or below counts as a very slow weapon, never a division by zero.
    THEAWAKEN_API float getAttackIntervalSeconds(float baseSeconds, float attackSpeed);

    // 3.12: the blood a hit splashes on the player.
    THEAWAKEN_API float getBloodAmount(float splashFactor, float damageDealt);
}
