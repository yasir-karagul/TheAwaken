// Public/CombatFramework/CombatTestDummy.h (TEMPORARY, test only)
#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "CombatTestDummy.generated.h"

class UAbilitySystemComponent;
class UAS_CoreVitals;
class UCombatComponent;

// TEMPORARY until Doc B12 / Doc R16 build the real NPC character. The project has no NPC character yet, so there is nothing for the Combat framework to hit
// except another player. This is the smallest NPC that the damage order can run against: its own Ability System Component, the core vitals set, and a Combat
// component. It is spawned by Awaken.Combat.SpawnDummy. Make a Blueprint child (BP_CombatDummy) and give it a skeletal mesh with a physics asset to test hit zones.
// Delete this class and the SpawnDummy command when the real NPC exists.
UCLASS(Blueprintable)
class THEAWAKEN_API ACombatTestDummy : public ACharacter, public IAbilitySystemInterface{
    GENERATED_BODY()

public:
    ACombatTestDummy();

    virtual void BeginPlay() override;
    virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Awaken|Combat|Test")
    float maxHP = 100.0f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Awaken|Combat|Test")
    float armor = 0.0f;

private:
    UPROPERTY()
    TObjectPtr<UAbilitySystemComponent> abilitySystem;
    UPROPERTY()
    TObjectPtr<UAS_CoreVitals> coreVitals;
    UPROPERTY()
    TObjectPtr<UCombatComponent> combat;
};
