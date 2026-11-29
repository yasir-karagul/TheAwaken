#include "SurvivalTickFramework/GE_SurvivalTiers.h"
#include "GameplayEffectComponents/TargetTagsGameplayEffectComponent.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "SurvivalTickFramework/02Tags/T_SurvivalTickFramework.h"

namespace{
    void addSurvivalAdditive(UGameplayEffect* effect, const FGameplayAttribute& attribute, float delta){
        FGameplayModifierInfo modifier;
        modifier.Attribute = attribute;
        modifier.ModifierOp = EGameplayModOp::Additive;
        modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(delta));
        effect->Modifiers.Add(modifier);
    }
}

void UGE_SurvivalTierBase::configure(const FGameplayTag& grantedTag, float staminaDrainDelta, float staminaRegenDelta, float maxStaminaDelta){
    DurationPolicy = EGameplayEffectDurationType::Infinite;
    if(!FMath::IsNearlyZero(staminaDrainDelta)){
        addSurvivalAdditive(this, UAS_CoreVitals::staminaDrainMultiplierAttribute(), staminaDrainDelta);
    }
    if(!FMath::IsNearlyZero(staminaRegenDelta)){
        addSurvivalAdditive(this, UAS_CoreVitals::staminaRegenMultiplierAttribute(), staminaRegenDelta);
    }
    if(!FMath::IsNearlyZero(maxStaminaDelta)){
        addSurvivalAdditive(this, UAS_CoreVitals::maxStaminaAttribute(), maxStaminaDelta);
    }
    // Constructors must use CreateDefaultSubobject with a name. AddComponent/FindOrAddComponent call NewObject with no name and crash here.
    UTargetTagsGameplayEffectComponent* tagsComponent = CreateDefaultSubobject<UTargetTagsGameplayEffectComponent>(TEXT("TargetTagsComponent"));
    FInheritedTagContainer tagChanges;
    tagChanges.Added.AddTag(grantedTag);
    tagsComponent->SetAndApplyTargetTagChanges(tagChanges);
    GEComponents.Add(tagsComponent);
}

//                                 grantedTag                              drain  regen    max stamina
UGE_SurvivalHunger1::UGE_SurvivalHunger1(){  configure(T_Survival_Tier_Debuff_Hunger_Tier1.GetTag(),  0.0f, -0.10f,   0.0f); }
UGE_SurvivalHunger2::UGE_SurvivalHunger2(){  configure(T_Survival_Tier_Debuff_Hunger_Tier2.GetTag(),  0.0f, -0.25f,   0.0f); }
UGE_SurvivalHunger3::UGE_SurvivalHunger3(){  configure(T_Survival_Tier_Debuff_Hunger_Tier3.GetTag(),  0.0f, -0.25f,   0.0f); }

UGE_SurvivalThirst1::UGE_SurvivalThirst1(){  configure(T_Survival_Tier_Debuff_Thirst_Tier1.GetTag(),  0.0f, -0.10f,   0.0f); }
UGE_SurvivalThirst2::UGE_SurvivalThirst2(){  configure(T_Survival_Tier_Debuff_Thirst_Tier2.GetTag(),  0.0f, -0.25f,   0.0f); }
UGE_SurvivalThirst3::UGE_SurvivalThirst3(){  configure(T_Survival_Tier_Debuff_Thirst_Tier3.GetTag(),  0.0f, -0.25f,   0.0f); }

UGE_SurvivalFatigue1::UGE_SurvivalFatigue1(){ configure(T_Survival_Tier_Debuff_Fatigue_Tier1.GetTag(), 0.25f, 0.0f,    0.0f); }
UGE_SurvivalFatigue2::UGE_SurvivalFatigue2(){ configure(T_Survival_Tier_Debuff_Fatigue_Tier2.GetTag(), 0.60f, 0.0f,    0.0f); }

UGE_SurvivalIllness1::UGE_SurvivalIllness1(){ configure(T_Survival_Tier_Debuff_Illness_Tier1.GetTag(), 0.0f, -0.05f,   0.0f); }
UGE_SurvivalIllness2::UGE_SurvivalIllness2(){ configure(T_Survival_Tier_Debuff_Illness_Tier2.GetTag(), 0.0f, -0.05f, -15.0f); }
UGE_SurvivalIllness3::UGE_SurvivalIllness3(){ configure(T_Survival_Tier_Debuff_Illness_Tier3.GetTag(), 0.0f, -0.10f, -15.0f); }
UGE_SurvivalIllness4::UGE_SurvivalIllness4(){ configure(T_Survival_Tier_Debuff_Illness_Tier4.GetTag(), 0.0f, -0.15f, -25.0f); }
