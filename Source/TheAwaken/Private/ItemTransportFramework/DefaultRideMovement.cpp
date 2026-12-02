#include "ItemTransportFramework/DefaultRideMovement.h"
#include "ItemTransportFramework/UTransportSettings.h"
#include "CameraFramework/FirstPersonCameraComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"

void UDefaultRideMovement::beginRideMovement_Implementation(ACharacter* rider, float travelYaw){
    if(rider == nullptr){
        return;
    }
    UCharacterMovementComponent* movement = rider->GetCharacterMovement();
    if(!savedControllerYaw.Contains(rider)){
        savedControllerYaw.Add(rider, rider->bUseControllerRotationYaw);
    }
    // R07 3.14: the body is locked facing the direction of travel; the camera may turn, the body does not follow it.
    rider->bUseControllerRotationYaw = false;
    rider->SetActorRotation(FRotator(0.0f, travelYaw, 0.0f));
    if(movement != nullptr){
        movement->StopMovementImmediately();
        // No walking, no sprinting (3.11): a custom mode with no physics; Transport places the character every frame.
        movement->SetMovementMode(MOVE_Custom, static_cast<uint8>(UTransportSettings::get()->ropeRideCustomMode));
        if(rider->HasAuthority()){
            // The host moves the rider itself; it must not fight the owning client's copy of the same computed position.
            movement->bIgnoreClientMovementErrorChecksAndCorrection = true;
        }
    }
    if(rider->IsLocallyControlled()){
        // 127c / Doc B04: about 90 degrees each way from the direction of travel; the player cannot look behind.
        if(AController* controller = rider->GetController()){
            const FRotator view = controller->GetControlRotation();
            controller->SetControlRotation(FRotator(view.Pitch, travelYaw, 0.0f));   // centre the limit
        }
        if(UFirstPersonCameraComponent* camera = rider->FindComponentByClass<UFirstPersonCameraComponent>()){
            camera->setLookLimit(travelYaw, UTransportSettings::get()->ropeRideLookLimit);
        }
    }
}

void UDefaultRideMovement::updateRideMovement_Implementation(ACharacter* rider, FVector location, float travelYaw){
    if(rider == nullptr){
        return;
    }
    rider->SetActorLocationAndRotation(location, FRotator(0.0f, travelYaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
}

void UDefaultRideMovement::endRideMovement_Implementation(ACharacter* rider, bool falls, FVector placeAt){
    if(rider == nullptr){
        return;
    }
    bool previousControllerYaw = false;
    if(savedControllerYaw.RemoveAndCopyValue(rider, previousControllerYaw)){
        rider->bUseControllerRotationYaw = previousControllerYaw;
    }
    if(!falls){
        rider->SetActorLocation(placeAt, false, nullptr, ETeleportType::TeleportPhysics);   // 3.8: released on the feet
    }
    if(UCharacterMovementComponent* movement = rider->GetCharacterMovement()){
        if(rider->HasAuthority()){
            movement->bIgnoreClientMovementErrorChecksAndCorrection = false;
        }
        // A placed rider settles on its feet in a frame; a released one falls under the normal rules (Doc R03 3.8, TD15).
        movement->SetMovementMode(MOVE_Falling);
    }
    if(rider->IsLocallyControlled()){
        if(UFirstPersonCameraComponent* camera = rider->FindComponentByClass<UFirstPersonCameraComponent>()){
            camera->clearLookLimit();
        }
    }
}
