#include "CombatFramework/CombatMath.h"

namespace CombatMath{

    float applyZone(float damage, float zoneMultiplier){
        return FMath::Max(0.0f, damage) * FMath::Max(0.0f, zoneMultiplier);
    }

    float applyBlock(float damage, float mitigationFraction){
        return FMath::Max(0.0f, damage) * (1.0f - FMath::Clamp(mitigationFraction, 0.0f, 1.0f));
    }

    bool isInsideFrontArc(const FVector& holderForward, const FVector& hitDirection, float halfAngleDegrees){
        const FVector forward = holderForward.GetSafeNormal2D();
        const FVector toAttacker = (-hitDirection).GetSafeNormal2D();
        if(forward.IsNearlyZero() || toAttacker.IsNearlyZero()){
            return false;
        }
        const float limit = FMath::Cos(FMath::DegreesToRadians(FMath::Clamp(halfAngleDegrees, 0.0f, 180.0f)));
        return FVector::DotProduct(forward, toAttacker) >= limit;
    }

    float applyWeaponArithmetic(float damage, float armor, float armorPenetrationPercent){
        const float penetration = FMath::Clamp(armorPenetrationPercent, 0.0f, 1.0f);
        return FMath::Max(0.0f, damage - FMath::Max(0.0f, armor) * (1.0f - penetration));
    }

    float applyMinimumAttackDamage(float damageBeforeArmor, float damageAfterArmor, float minimumAttackDamage){
        if(damageBeforeArmor <= 0.0f){
            return 0.0f;
        }
        return FMath::Max(damageAfterArmor, FMath::Max(0.0f, minimumAttackDamage));
    }

    float getChargeFraction(double elapsedSeconds, float fullDrawSeconds){
        if(fullDrawSeconds <= 0.0f){
            return 1.0f;
        }
        return FMath::Clamp(static_cast<float>(elapsedSeconds / fullDrawSeconds), 0.0f, 1.0f);
    }

    float getChargedDamage(float damage, float charge, float minChargeDamageFraction){
        const float fraction = FMath::Clamp(minChargeDamageFraction, 0.0f, 1.0f);
        return FMath::Max(0.0f, damage) * FMath::Lerp(fraction, 1.0f, FMath::Clamp(charge, 0.0f, 1.0f));
    }

    float getSpreadHalfAngleDegrees(float charge, float maxSpreadDegrees){
        return FMath::Max(0.0f, maxSpreadDegrees) * (1.0f - FMath::Clamp(charge, 0.0f, 1.0f));
    }

    float getAttackIntervalSeconds(float baseSeconds, float attackSpeed){
        return FMath::Max(0.0f, baseSeconds) / FMath::Max(attackSpeed, 0.01f);
    }

    float getBloodAmount(float splashFactor, float damageDealt){
        return FMath::Max(0.0f, splashFactor) * FMath::Max(0.0f, damageDealt);
    }
}
