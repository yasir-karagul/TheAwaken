#include "CharacterAnimationFramework/AwakenRideMovement.h"
#include "CharacterAnimationFramework/AwakenMovementComponent.h"
#include "CharacterAnimationFramework/CharacterAnimationLog.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemTransportFramework/DefaultRideMovement.h"
#include "GameFramework/Character.h"

namespace AwakenRideMovementLocal{
    UAwakenMovementComponent* movementOf(ACharacter* rider){
        return rider != nullptr ? Cast<UAwakenMovementComponent>(rider->GetCharacterMovement()) : nullptr;
    }
}

void UAwakenRideMovement::beginRideMovement_Implementation(ACharacter* rider, float travelYaw){
    if(UAwakenMovementComponent* movement = AwakenRideMovementLocal::movementOf(rider)){
        movement->beginRopeRide(travelYaw);
    }
}

void UAwakenRideMovement::updateRideMovement_Implementation(ACharacter* rider, FVector location, float travelYaw){
    if(UAwakenMovementComponent* movement = AwakenRideMovementLocal::movementOf(rider)){
        movement->setRopeRideTarget(location, travelYaw);
    }
}

void UAwakenRideMovement::endRideMovement_Implementation(ACharacter* rider, bool falls, FVector placeAt){
    if(UAwakenMovementComponent* movement = AwakenRideMovementLocal::movementOf(rider)){
        movement->endRopeRide(falls, placeAt);
    }
}

void UAwakenRideMovement::ensureRegistered(const UObject* worldContext){
    UInventoryServices* services = UInventoryServices::get(worldContext);
    if(services == nullptr){
        return;
    }
    const UObject* current = services->getSeam(UBPI_RideMovement::StaticClass());
    if(current != nullptr && !current->IsA<UDefaultRideMovement>()){
        return;   // R07's mover already, or a test stub
    }
    services->registerSeam(UBPI_RideMovement::StaticClass(), NewObject<UAwakenRideMovement>(services));
    CHARACTER_LOG(Log, worldContext, "RopeRide: R07's mover replaces B09's TEMPORARY default");
}
