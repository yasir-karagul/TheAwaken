#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_BuildKeepOut.generated.h"

UINTERFACE(BlueprintType)
class UBPI_BuildKeepOut : public UInterface{
    GENERATED_BODY()
};

// BD15. An actor with a footprint where nothing may be built: the arrival ground beside a Save Point, a Friendly checkpoint,
// a lying death bag (B01 3.1, A110), an enemy checkpoint or a guard spawn point (10.1, A107/A111). Building asks every
// implementing actor near a placement. Owners: R13 (via the piece's keepOutExtent), B02, R14.
class THEAWAKEN_API IBPI_BuildKeepOut{
    GENERATED_BODY()

public:
    // Query. True when a box with this centre, half size and yaw (degrees) touches the actor's keep-out footprint.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Building") bool isBoxKeptOut(FVector boxCenter, FVector boxExtent, float boxYawDegrees) const;
};
