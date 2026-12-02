// Private/AINPCFramework/FactionComponent.cpp
#include "AINPCFramework/FactionComponent.h"
#include "AINPCFramework/AINPCLibrary.h"

UFactionComponent::UFactionComponent(){
    PrimaryComponentTick.bCanEverTick = false;
}

void UFactionComponent::initialize(const FGameplayTag& newFactionTag){
    factionTag = newFactionTag;
}

E_FactionRelationship UFactionComponent::getRelationTo(const AActor* other) const{
    return UAINPCLibrary::getFactionRelation(this, factionTag, UAINPCLibrary::getFactionOf(other));
}
