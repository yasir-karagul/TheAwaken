// Private/CoopTests/CoopTestInteractables.h
// Co-op tests only (Doc B18 guide Step 12). A hold object whose tag and lock policy the test chooses (cases 6, 18 and 19 need an Escape hold,
// a hands-free tag and a None object, which the three placed test actors do not have), and an ear that records noise calls (case 16).
#pragma once

#include "CoreMinimal.h"
#include "CombatFramework/03Interfaces/BPI_CombatNoise.h"
#include "InteractionCoreFramework/Testing/TestInteractables.h"
#include "CoopTestInteractables.generated.h"

UCLASS(NotBlueprintable, NotPlaceable, Transient)
class THEAWAKEN_API ACoopTestHoldVariant : public ATestHold{
    GENERATED_BODY()
public:
    // Host only: the host decides the request, so a guest's copy keeps the defaults.
    UPROPERTY()
    FGameplayTag testTag;
    UPROPERTY()
    E_InteractionLockPolicy testPolicy = E_InteractionLockPolicy::Exclusive;

    virtual FGameplayTag getInteractionTag_Implementation() const override;
    virtual E_InteractionLockPolicy getLockPolicy_Implementation() const override;
};

// Stands in for Doc B12 on the one hearing entry point (IBPI_CombatNoise) while a test runs.
UCLASS(Transient)
class THEAWAKEN_API UCoopTestNoiseEar : public UObject, public IBPI_CombatNoise{
    GENERATED_BODY()
public:
    int32 calls = 0;
    FVector lastLocation = FVector::ZeroVector;
    float lastLoudness = 0.0f;
    FGameplayTag lastTag;
    TWeakObjectPtr<AActor> lastInstigator;

    virtual void reportNoise_Implementation(FVector location, float loudness, FGameplayTag noiseTag, AActor* instigator) override;
};
