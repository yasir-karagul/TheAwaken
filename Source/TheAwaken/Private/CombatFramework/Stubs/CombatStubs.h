// Private/CombatFramework/Stubs/CombatStubs.h (TEMPORARY)
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CombatFramework/03Interfaces/BPI_CombatFaction.h"
#include "CombatFramework/03Interfaces/BPI_CombatNoise.h"
#include "CombatStubs.generated.h"

// Answers only when Doc B12 did not register (UAIServices replaces it when Doc B12 is initialized). A pawn tagged "Awaken.FriendlyNpc"
// (an Actor Tag) counts as a friendly NPC; any other pawn with no PlayerState counts as an enemy. Combat's self-test swaps it in for its run.
UCLASS()
class UStubCombatFaction : public UObject, public IBPI_CombatFaction{
    GENERATED_BODY()

public:
    virtual bool isFriendlyNpc_Implementation(AActor* actor) override;
    virtual bool isEnemy_Implementation(AActor* actor) override;
};

// Answers only when Doc B12 did not register (UAIServices replaces it when Doc B12 is initialized). Logs the stimulus and does nothing else.
UCLASS()
class UStubCombatNoise : public UObject, public IBPI_CombatNoise{
    GENERATED_BODY()

public:
    virtual void reportNoise_Implementation(FVector location, float loudness, FGameplayTag noiseTag, AActor* instigator) override;
};
