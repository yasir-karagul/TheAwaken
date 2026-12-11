#include "CharacterAnimationFramework/ClimbablePieceActor.h"
#include "GameFrameworkClassTable/AwakenNetWake.h"   // FIX-5
#include "CharacterAnimationFramework/AwakenMovementComponent.h"
#include "CharacterAnimationFramework/DA_ClimbKind.h"
#include "CharacterAnimationFramework/02Tags/T_CharacterAnimationFramework.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "GameFramework/Character.h"
#include "Net/UnrealNetwork.h"

AClimbablePieceActor::AClimbablePieceActor(){
}

void AClimbablePieceActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(AClimbablePieceActor, occupant);
}

FS_ClimbRoute AClimbablePieceActor::getClimbRoute_Implementation() const{
    FS_ClimbRoute route;
    FVector bottom;
    FVector top;
    FVector climbingSide;
    if(!ABuildingPieceActor::getClimbRoute(bottom, top, climbingSide)){
        return route;   // not a climbing piece: an invalid route
    }
    route.bottomPoint = bottom;
    route.topPoint = top;
    route.facing = -climbingSide;   // the climber stands on the climbing side (+X) and faces the piece
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    const UDA_ClimbKind* kind = definition != nullptr ? definition->climbKind.LoadSynchronous() : nullptr;
    route.climbKind = kind != nullptr ? kind->kindTag : FGameplayTag();
    route.requiresUnlock = false;   // ladders and fixed climbing ropes need no unlock (3.7)
    return route;
}

bool AClimbablePieceActor::isOccupied_Implementation() const{
    return occupant != nullptr;
}

void AClimbablePieceActor::setOccupant_Implementation(ACharacter* character){
    if(!HasAuthority() || character == nullptr){
        return;
    }
    AwakenNet::wakeForWrite(this);   // OPT-ANI-006: a ladder or rope piece sleeps after placement
    occupant = character;
    registerUse(T_Locomotion_State_Climb, character);   // B01 refuses hand demolition while a piece is in use (BD12)
}

void AClimbablePieceActor::clearOccupant_Implementation(){
    if(!HasAuthority()){
        return;
    }
    AwakenNet::wakeForWrite(this);   // OPT-ANI-006
    if(occupant != nullptr){
        unregisterUse(T_Locomotion_State_Climb, occupant);
    }
    occupant = nullptr;
}

FGameplayTag AClimbablePieceActor::getInteractionTag_Implementation() const{
    return T_Interaction_Climb;
}

E_InteractionKind AClimbablePieceActor::getInteractionKind_Implementation() const{
    return E_InteractionKind::Press;
}

bool AClimbablePieceActor::canInteract_Implementation(AActor* instigator, FGameplayTag& failReason) const{
    return UAwakenMovementComponent::canClimbFor(const_cast<AClimbablePieceActor*>(this), instigator, failReason);
}

FS_InteractionPrompt AClimbablePieceActor::getPrompt_Implementation(AActor* instigator) const{
    FS_InteractionPrompt prompt;
    prompt.verbText = TEXT("Character.Prompt.Climb");   // a text key (R10 3.3), PLACEHOLDER
    return prompt;
}

void AClimbablePieceActor::interact_Implementation(AActor* instigator){
    UAwakenMovementComponent::handleClimbPress(this, instigator);
}

E_InteractionLockPolicy AClimbablePieceActor::getLockPolicy_Implementation() const{
    return E_InteractionLockPolicy::None;
}

bool AClimbablePieceActor::getNoise_Implementation(FS_InteractionNoise& noise) const{
    return false;
}

int32 AClimbablePieceActor::getInteractionPriority_Implementation() const{
    return 0;
}

bool AClimbablePieceActor::isInteractableBy_Implementation(AActor* instigator) const{
    const UDA_BuildingPieceDefinition* definition = findDefinition();
    return definition != nullptr && definition->isClimbable();
}
