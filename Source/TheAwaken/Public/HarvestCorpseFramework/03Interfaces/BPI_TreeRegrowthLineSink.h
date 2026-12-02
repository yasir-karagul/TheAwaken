#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_TreeRegrowthLineSink.generated.h"

UINTERFACE(BlueprintType)
class UBPI_TreeRegrowthLineSink : public UInterface{
    GENERATED_BODY()
};

// OUTGOING, owner Doc B09. Doc B08 3.5 / B09 3.5: "a regrowing tree that touches a rope destroys the rope". B09's
// UTransportSubsystem::destroyLinesTouchingBox(box) implements it (B09 guide TD18): only the line goes, never its ends.
class THEAWAKEN_API IBPI_TreeRegrowthLineSink{
    GENERATED_BODY()

public:
    // Host. Returns how many lines were removed.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Harvest")
    int32 destroyLinesTouchingBox(UObject* worldContext, const FBox& box);
};
