// Public/SurvivalTickFramework/GE_SurvivalTiers.h
#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GameplayTagContainer.h"
#include "GE_SurvivalTiers.generated.h"

// Doc B03 3.2, 3.3, 3.4 and R04-R08-IG9. The tier effects. Every one is an INFINITE effect that:
//   - grants its tag Survival.Tier.Debuff.<Meter>.Tier<N> (Doc B03 3.9: Doc R07 reads it to slow walking, Camera and Audio may read it), and
//   - adds a delta to StaminaDrainMultiplier, StaminaRegenMultiplier or the maximum stamina of Doc R08 (all three attributes use the
//     Additive operation: the multipliers start at 1.0, so a delta of -0.25 means "x0.75").
// Only one tier effect per meter is active at a time, so each tier repeats the penalties of the tiers below it.
// The numbers below are PLACEHOLDERS (Doc B03 13). To tune without code, make a Blueprint child of a class, change the modifiers
// there, and put the child into tierEffects of the meter's DA_SurvivalMeterDefinition.
// Keep the sum of the regeneration deltas of every meter at once above -1, or the multiplier goes negative (Hunger -0.25, Thirst -0.25
// and Illness -0.15 leave 0.35).
UCLASS(Abstract)
class THEAWAKEN_API UGE_SurvivalTierBase : public UGameplayEffect{
    GENERATED_BODY()
protected:
    // Call once, from the constructor of a child. A delta of 0 adds no modifier.
    void configure(const FGameplayTag& grantedTag, float staminaDrainDelta, float staminaRegenDelta, float maxStaminaDelta);
};

// ---- Hunger: tier 1 Peckish, tier 2 Hungry, tier 3 Starving ----
UCLASS()
class THEAWAKEN_API UGE_SurvivalHunger1 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalHunger1();
};

UCLASS()
class THEAWAKEN_API UGE_SurvivalHunger2 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalHunger2();
};

// Tier 3 costs health through the meter timer (hpDrainPerGameHourByTier), not through this effect.
UCLASS()
class THEAWAKEN_API UGE_SurvivalHunger3 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalHunger3();
};

// ---- Thirst: tier 1 Thirsty, tier 2 Dehydrated, tier 3 Parched ----
UCLASS()
class THEAWAKEN_API UGE_SurvivalThirst1 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalThirst1();
};

UCLASS()
class THEAWAKEN_API UGE_SurvivalThirst2 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalThirst2();
};

UCLASS()
class THEAWAKEN_API UGE_SurvivalThirst3 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalThirst3();
};

// ---- Fatigue: tier 1 Tired, tier 2 Exhausted. Stamina drains faster (Doc R08), walking slows through Doc R07 (3.9). ----
UCLASS()
class THEAWAKEN_API UGE_SurvivalFatigue1 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalFatigue1();
};

UCLASS()
class THEAWAKEN_API UGE_SurvivalFatigue2 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalFatigue2();
};

// ---- Illness: tier 1 stamina penalty, tier 2 lower maximum stamina and the low-light vision penalty (a tag for Camera),
//      tier 3 movement penalty (tag for Doc R07) and periodic health loss, tier 4 Critical ----
UCLASS()
class THEAWAKEN_API UGE_SurvivalIllness1 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalIllness1();
};

UCLASS()
class THEAWAKEN_API UGE_SurvivalIllness2 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalIllness2();
};

UCLASS()
class THEAWAKEN_API UGE_SurvivalIllness3 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalIllness3();
};

UCLASS()
class THEAWAKEN_API UGE_SurvivalIllness4 : public UGE_SurvivalTierBase{
    GENERATED_BODY()
public:
    UGE_SurvivalIllness4();
};
