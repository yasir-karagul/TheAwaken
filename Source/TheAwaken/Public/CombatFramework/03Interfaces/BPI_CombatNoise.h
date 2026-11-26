#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/Interface.h"
#include "BPI_CombatNoise.generated.h"

class AActor;

// The seam for the hearing stimulus of a firearm shot (R03 3.4a). Doc B12 owns the hearing entry point.
// The Interaction framework still logs a PLACEHOLDER line for the same hook, so this one is a seam too, not a call into B12.
UINTERFACE(BlueprintType)
class UBPI_CombatNoise : public UInterface{
    GENERATED_BODY()
};

class IBPI_CombatNoise{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    void reportNoise(FVector location, float loudness, FGameplayTag noiseTag, AActor* instigator);
};
