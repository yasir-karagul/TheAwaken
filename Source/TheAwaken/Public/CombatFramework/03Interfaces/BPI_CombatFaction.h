#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_CombatFaction.generated.h"

class AActor;

// The seam Combat uses to ask the faction system (Doc B12) two questions (R03 3.7 steps 1 and 5, 3.12). Doc00 4.2: no direct reference to a framework that is not built.
// Doc B12 registers the real implementation with UInventoryServices::registerSeam; until then UStubCombatFaction answers.
UINTERFACE(BlueprintType)
class UBPI_CombatFaction : public UInterface{
    GENERATED_BODY()
};

class IBPI_CombatFaction{
    GENERATED_BODY()

public:
    // A friendly NPC cannot be damaged by a player (step 1).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    bool isFriendlyNpc(AActor* actor);

    // An enemy source gets the difficulty damage multiplier (step 5), and a hit between a player and an enemy can splash blood (3.12).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    bool isEnemy(AActor* actor);
};
