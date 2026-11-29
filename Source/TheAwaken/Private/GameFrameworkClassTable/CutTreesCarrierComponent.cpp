#include "GameFrameworkClassTable/CutTreesCarrierComponent.h"
#include "HarvestCorpseFramework/HarvestSubsystem.h"
#include "Net/UnrealNetwork.h"

UCutTreesCarrierComponent::UCutTreesCarrierComponent(){
    SetIsReplicatedByDefault(true);
    PrimaryComponentTick.bCanEverTick = false;
}

void UCutTreesCarrierComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(UCutTreesCarrierComponent, cutTrees);
}

void UCutTreesCarrierComponent::setCutTrees(const TArray<FS_CutTreeView>& views){
    if(GetOwner() == nullptr || !GetOwner()->HasAuthority()){
        return;
    }
    cutTrees = views;
    GetOwner()->ForceNetUpdate();
}

void UCutTreesCarrierComponent::OnRep_cutTrees(const TArray<FS_CutTreeView>& previous){
    if(UHarvestSubsystem* harvest = UHarvestSubsystem::get(this)){
        harvest->applyCutTreeViews(cutTrees, previous);
    }
}
