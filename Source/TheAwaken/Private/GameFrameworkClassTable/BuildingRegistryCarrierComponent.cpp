// Private/GameFrameworkClassTable/BuildingRegistryCarrierComponent.cpp
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "Net/UnrealNetwork.h"

UBuildingRegistryCarrierComponent::UBuildingRegistryCarrierComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UBuildingRegistryCarrierComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UBuildingRegistryCarrierComponent, remainingMaterials);
}

TArray<FS_BuildMaterialCost> UBuildingRegistryCarrierComponent::getRemainingMaterials() const{
    return remainingMaterials;
}

void UBuildingRegistryCarrierComponent::setRemainingMaterials(const TArray<FS_BuildMaterialCost>& totals){
    remainingMaterials = totals;
    onTotalsChanged.Broadcast();   // the host's own widget; clients get OnRep
}

void UBuildingRegistryCarrierComponent::OnRep_remainingMaterials(){
    onTotalsChanged.Broadcast();
}
