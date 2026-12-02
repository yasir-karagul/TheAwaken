#include "HarvestCorpseFramework/HarvestSourceComponent.h"
#include "GameFramework/Actor.h"

UHarvestSourceComponent::UHarvestSourceComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(false);
}

UHarvestSourceComponent* UHarvestSourceComponent::findOn(const AActor* actor){
    return actor != nullptr ? actor->FindComponentByClass<UHarvestSourceComponent>() : nullptr;
}
