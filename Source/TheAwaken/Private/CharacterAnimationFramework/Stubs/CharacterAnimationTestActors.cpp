#include "CharacterAnimationFramework/Stubs/CharacterAnimationTestActors.h"
#include "CharacterAnimationFramework/AwakenMovementComponent.h"
#include "CharacterAnimationFramework/BreathComponent.h"

ACharacterAnimationTestCharacter::ACharacterAnimationTestCharacter(const FObjectInitializer& objectInitializer)
    : Super(objectInitializer.SetDefaultSubobjectClass<UAwakenMovementComponent>(ACharacter::CharacterMovementComponentName)){
    breath = CreateDefaultSubobject<UBreathComponent>(TEXT("Breath"));
    bUseControllerRotationYaw = false;
}
