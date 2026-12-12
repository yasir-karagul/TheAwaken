#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "GameplayTagContainer.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "FanOutTestListener.generated.h"

// FIX-9 tests only: counts the Combat.DamageApplied messages the fan-out router hands to it.
UCLASS(Transient)
class UFanOutTestListener : public UObject{
    GENERATED_BODY()

public:
    void onDamage(FGameplayTag channel, const FS_DamageEvent& damage){
        calls++;
        lastVictim = damage.victim;
    }

    int32 calls = 0;
    TWeakObjectPtr<AActor> lastVictim;
};
