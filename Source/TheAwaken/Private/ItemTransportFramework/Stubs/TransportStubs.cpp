#include "ItemTransportFramework/Stubs/TransportStubs.h"

void UStubRideMovement::beginRideMovement_Implementation(ACharacter* rider, float travelYaw){
    beginCount++;
    lastTravelYaw = travelYaw;
}

void UStubRideMovement::updateRideMovement_Implementation(ACharacter* rider, FVector location, float travelYaw){
    updateCount++;
}

void UStubRideMovement::endRideMovement_Implementation(ACharacter* rider, bool falls, FVector placeAt){
    endCount++;
    lastFalls = falls;
    lastPlaceAt = placeAt;
}
