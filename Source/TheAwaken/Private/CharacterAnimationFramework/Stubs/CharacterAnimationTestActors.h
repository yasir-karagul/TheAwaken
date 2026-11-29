#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CharacterAnimationTestActors.generated.h"

class UBreathComponent;

// Test only: a character with R07's movement component and breath component, and nothing else (no ability system, no Combat).
UCLASS()
class ACharacterAnimationTestCharacter : public ACharacter{
    GENERATED_BODY()

public:
    ACharacterAnimationTestCharacter(const FObjectInitializer& objectInitializer);

    UPROPERTY(VisibleAnywhere) TObjectPtr<UBreathComponent> breath;
};
