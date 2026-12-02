#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "ItemTransportFramework/03Interfaces/BPI_RideMovement.h"
#include "DefaultRideMovement.generated.h"

// TEMPORARY until Doc R07 builds RopeRide (R07 3.6, 3.14). R07 registers its own IBPI_RideMovement and this one is no longer used.
// MOVE_Custom with no physics: the host and the owning client place the character from the ride's start time and duration;
// the host does not correct the owning client during the ride; simulated proxies follow the character's normal movement.
UCLASS()
class THEAWAKEN_API UDefaultRideMovement : public UObject, public IBPI_RideMovement{
    GENERATED_BODY()

public:
    virtual void beginRideMovement_Implementation(ACharacter* rider, float travelYaw) override;
    virtual void updateRideMovement_Implementation(ACharacter* rider, FVector location, float travelYaw) override;
    virtual void endRideMovement_Implementation(ACharacter* rider, bool falls, FVector placeAt) override;

private:
    // The character's own setting, put back when the ride ends. Per machine.
    TMap<TWeakObjectPtr<ACharacter>, bool> savedControllerYaw;
};
