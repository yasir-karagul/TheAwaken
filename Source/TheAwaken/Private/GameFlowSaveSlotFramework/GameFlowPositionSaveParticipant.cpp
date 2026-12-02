#include "GameFlowSaveSlotFramework/GameFlowPositionSaveParticipant.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "ItemTransportFramework/TransportSubsystem.h"
#include "CharacterAnimationFramework/AwakenMovementComponent.h"
#include "GameFramework/Character.h"

UGameFlowPositionSaveParticipant::UGameFlowPositionSaveParticipant(){
    saveKey = TEXT("Position.Character");   // PROPOSED (decision D8). Never rename or reuse after release (Doc02 19.3)
    scope = E_SaveScope::Character;
    snapshotVersion = 1;
}

bool UGameFlowPositionSaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    const APlayerState* playerState = Cast<APlayerState>(GetOwner());
    const APawn* pawn = playerState != nullptr ? playerState->GetPawn() : nullptr;
    if(pawn == nullptr){
        return false;   // no pawn (downed, away, not spawned): Save keeps the previous record
    }
    FS_GameFlowPositionRecord record;
    record.location = pawn->GetActorLocation();
    // Doc R07 9.6: a climb is never saved; a climber is written at the bottom of the route (getSaveLocation).
    if(const ACharacter* character = Cast<ACharacter>(pawn)){
        if(const UAwakenMovementComponent* awakenMovement = Cast<UAwakenMovementComponent>(character->GetCharacterMovement())){
            record.location = awakenMovement->getSaveLocation();
        }
    }
    // Doc B09 3.11 (S4-F11) / Doc R13 3.3: a rider is written at the end the ride heads to; the ride itself continues.
    if(const UTransportSubsystem* transport = UTransportSubsystem::get(pawn)){
        FVector rideEnd = FVector::ZeroVector;
        if(transport->getSavePositionFor(pawn, rideEnd)){
            record.location = rideEnd;
        }
    }
    const AController* controller = pawn->GetController();
    record.yaw = controller != nullptr ? controller->GetControlRotation().Yaw : pawn->GetActorRotation().Yaw;
    snapshot = FInstancedStruct::Make(record);
    return true;
}

bool UGameFlowPositionSaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 /*savedVersion*/){
    // GetPtr, not Get: a missing or renamed struct returns null and refuses the restore instead of crashing.
    const FS_GameFlowPositionRecord* record = snapshot.GetPtr<FS_GameFlowPositionRecord>();
    if(record == nullptr){
        return false;
    }
    restoredLocation = record->location;
    restoredYaw = record->yaw;
    hasRestoredPosition = true;
    return true;
}

bool UGameFlowPositionSaveParticipant::getRestoredPosition(FVector& location, float& yaw) const{
    location = restoredLocation;
    yaw = restoredYaw;
    return hasRestoredPosition;
}

void UGameFlowPositionSaveParticipant::clearRestoredPosition(){
    hasRestoredPosition = false;
}
