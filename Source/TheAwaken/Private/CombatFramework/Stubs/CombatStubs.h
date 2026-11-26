// Private/CombatFramework/Stubs/CombatStubs.h (TEMPORARY)
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CombatFramework/03Interfaces/BPI_CombatFaction.h"
#include "CombatFramework/03Interfaces/BPI_CombatNoise.h"
#include "CombatStubs.generated.h"

// TEMPORARY until Doc B12 is built. A pawn tagged "Awaken.FriendlyNpc" (an Actor Tag, not a Gameplay Tag) counts as a friendly NPC.
// Any other pawn with no PlayerState counts as an enemy. Doc B12 replaces this with the real faction system.
UCLASS()
class UStubCombatFaction : public UObject, public IBPI_CombatFaction{
    GENERATED_BODY()

public:
    virtual bool isFriendlyNpc_Implementation(AActor* actor) override;
    virtual bool isEnemy_Implementation(AActor* actor) override;
};

// TEMPORARY until Doc B12 is built. Logs the stimulus and does nothing else.
UCLASS()
class UStubCombatNoise : public UObject, public IBPI_CombatNoise{
    GENERATED_BODY()

public:
    virtual void reportNoise_Implementation(FVector location, float loudness, FGameplayTag noiseTag, AActor* instigator) override;
};
