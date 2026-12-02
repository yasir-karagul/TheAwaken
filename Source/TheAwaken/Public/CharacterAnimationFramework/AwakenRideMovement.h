#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "ItemTransportFramework/03Interfaces/BPI_RideMovement.h"
#include "AwakenRideMovement.generated.h"

// R07 Step 10 RopeRide, through Doc B09's seam (TD14): B09 owns when a ride starts, how long it lasts and what ends it; R07 owns the
// locked movement and the look limit. Replaces B09's TEMPORARY UDefaultRideMovement with one registration. The position comes from
// B09's line actor (its replicated start time and duration), so R07 keeps no copy of the ride state (guide 10 item 2).
UCLASS()
class THEAWAKEN_API UAwakenRideMovement : public UObject, public IBPI_RideMovement{
    GENERATED_BODY()

public:
    virtual void beginRideMovement_Implementation(ACharacter* rider, float travelYaw) override;
    virtual void updateRideMovement_Implementation(ACharacter* rider, FVector location, float travelYaw) override;
    virtual void endRideMovement_Implementation(ACharacter* rider, bool falls, FVector placeAt) override;

    // Registers R07's mover in R01's seam registry unless something other than B09's default (a test stub) is already there.
    static void ensureRegistered(const UObject* worldContext);
};
