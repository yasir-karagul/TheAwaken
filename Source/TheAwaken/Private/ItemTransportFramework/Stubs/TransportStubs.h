#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "ItemTransportFramework/03Interfaces/BPI_RideMovement.h"
#include "TransportStubs.generated.h"

// Test only: records what Transport asked of the RopeRide mode and moves nothing.
UCLASS()
class UStubRideMovement : public UObject, public IBPI_RideMovement{
    GENERATED_BODY()

public:
    int32 beginCount = 0;
    int32 updateCount = 0;
    int32 endCount = 0;
    bool lastFalls = false;
    FVector lastPlaceAt = FVector::ZeroVector;
    float lastTravelYaw = 0.0f;

    virtual void beginRideMovement_Implementation(ACharacter* rider, float travelYaw) override;
    virtual void updateRideMovement_Implementation(ACharacter* rider, FVector location, float travelYaw) override;
    virtual void endRideMovement_Implementation(ACharacter* rider, bool falls, FVector placeAt) override;
};
