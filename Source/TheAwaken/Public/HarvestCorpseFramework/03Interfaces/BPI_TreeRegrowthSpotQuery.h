#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_TreeRegrowthSpotQuery.generated.h"

UINTERFACE(BlueprintType)
class UBPI_TreeRegrowthSpotQuery : public UInterface{
    GENERATED_BODY()
};

// OUTGOING, owner Doc B01. Doc B08 3.5: "Regrowth is postponed, and retried each day, while a building piece, a build site,
// a container or a character occupies the spot; pieces are never destroyed." B01 answers from its records, so it works while the
// area is unloaded. Until B01 is built, UStubTreeRegrowthSpotQuery does a world overlap (HV1.5).
class THEAWAKEN_API IBPI_TreeRegrowthSpotQuery{
    GENERATED_BODY()

public:
    // Host. True when something that must not be destroyed stands in the box. blockerName is for the log only.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Harvest")
    bool isRegrowthSpotBlocked(UObject* worldContext, const FBox& box, FString& blockerName);
};
