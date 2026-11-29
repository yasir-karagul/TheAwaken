// TEMPORARY, test only: see CombatTestDummy.h.
#include "CombatFramework/CombatTestDummy.h"
#include "CombatFramework/CombatComponent.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "AbilitySystemComponent.h"

ACombatTestDummy::ACombatTestDummy(){
    abilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
    abilitySystem->SetIsReplicated(true);
    abilitySystem->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
    // An attribute set that is a default subobject of the owner is added to its Ability System Component automatically.
    coreVitals = CreateDefaultSubobject<UAS_CoreVitals>(TEXT("CoreVitals"));
    combat = CreateDefaultSubobject<UCombatComponent>(TEXT("Combat"));
}

UAbilitySystemComponent* ACombatTestDummy::GetAbilitySystemComponent() const{
    return abilitySystem;
}

void ACombatTestDummy::BeginPlay(){
    Super::BeginPlay();
    abilitySystem->InitAbilityActorInfo(this, this);
    if(HasAuthority()){
        // The same call Stats makes for a real NPC (R08 S1): maximum and current health, armor, no stamina, not essential.
        coreVitals->initializeNpc(nullptr, maxHP, armor, false, false);
    }
}
