#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_RideMovement.generated.h"

class ACharacter;

UINTERFACE(BlueprintType)
class UBPI_RideMovement : public UInterface{
    GENERATED_BODY()
};

// Doc R07 owns the RopeRide movement mode (R07 3.6, 3.14); Doc B09 owns when it starts, how long it lasts and what ends it.
// Transport calls these through R01's seam registry. Until R07 exists, UDefaultRideMovement (TEMPORARY) is registered.
// R07 replaces it with one line: UInventoryServices::get(world)->registerSeam(UBPI_RideMovement::StaticClass(), myMover);
class THEAWAKEN_API IBPI_RideMovement{
    GENERATED_BODY()

public:
    // Every machine that shows the rider, once. RopeRide: no walking or sprinting, the body faces travelYaw,
    // the camera turns within RopeRideLookLimit on the owning machine (R07 3.14, Doc B04).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Transport")
    void beginRideMovement(ACharacter* rider, float travelYaw);

    // The host and the owning client, every frame of the ride: where the rider is now (computed, never replicated, 3.3).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Transport")
    void updateRideMovement(ACharacter* rider, FVector location, float travelYaw);

    // Every machine that shows the rider, once. falls = leave into the normal falling state from where the rider is
    // (Doc R03 3.8); otherwise place the rider on its feet at placeAt (Arrived, Disconnected).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Transport")
    void endRideMovement(ACharacter* rider, bool falls, FVector placeAt);
};
