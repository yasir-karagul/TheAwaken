// Private/CoopTests/CoopTestInteractables.cpp
#include "CoopTests/CoopTestInteractables.h"

FGameplayTag ACoopTestHoldVariant::getInteractionTag_Implementation() const{
    return testTag.IsValid() ? testTag : Super::getInteractionTag_Implementation();
}

E_InteractionLockPolicy ACoopTestHoldVariant::getLockPolicy_Implementation() const{
    return testPolicy;
}

void UCoopTestNoiseEar::reportNoise_Implementation(FVector location, float loudness, FGameplayTag noiseTag, AActor* instigator){
    calls++;
    lastLocation = location;
    lastLoudness = loudness;
    lastTag = noiseTag;
    lastInstigator = instigator;
}
