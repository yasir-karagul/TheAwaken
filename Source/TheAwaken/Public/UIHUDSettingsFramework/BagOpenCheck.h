#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "GameplayTagContainer.h"
#include "BagOpenCheck.generated.h"

class ACharacter;

// Where the bag can open (B17 3.6). It runs once, at the key press, before any animation. Because the
// player cannot move while the bag is open there is no continuous check. This is a client-side
// convenience, not a server security rule: opening is local, a cheater gains nothing (S12b-D10).
UCLASS()
class THEAWAKEN_API UBagOpenCheck : public UBlueprintFunctionLibrary{
    GENERATED_BODY()

public:
    // fromStation: a crafting station opens the bag, which skips ONLY the place checks. A Bagless
    // player, or one carrying a heavy item, still cannot open it.
    UFUNCTION(BlueprintCallable, Category="UI|Bag")
    static bool canOpenBag(ACharacter* character, bool fromStation, FGameplayTag& refusalReason);
};
