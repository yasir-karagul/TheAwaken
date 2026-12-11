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

void UCutTreesCarrierComponent::BeginPlay(){
    Super::BeginPlay();
    cutTrees.onReceived.BindUObject(this, &UCutTreesCarrierComponent::onListReceived);
}

void UCutTreesCarrierComponent::setCutTrees(const TArray<FS_CutTreeView>& views){
    if(GetOwner() == nullptr || !GetOwner()->HasAuthority()){
        return;
    }
    TMap<FGuid, int32> indexById;
    for(int32 index = 0; index < cutTrees.items.Num(); index++){
        indexById.Add(cutTrees.items[index].view.treeId, index);
    }
    TSet<FGuid> wanted;
    for(const FS_CutTreeView& view : views){
        wanted.Add(view.treeId);
        if(const int32* found = indexById.Find(view.treeId)){
            FS_CutTreeItem& item = cutTrees.items[*found];
            if(item.view.state != view.state || item.view.stage != view.stage){
                item.view = view;
                cutTrees.MarkItemDirty(item);
            }
        }else{
            FS_CutTreeItem& item = cutTrees.items.AddDefaulted_GetRef();
            item.view = view;
            cutTrees.MarkItemDirty(item);
        }
    }
    const int32 removed = cutTrees.items.RemoveAll([&wanted](const FS_CutTreeItem& item){
        return !wanted.Contains(item.view.treeId);
    });
    if(removed > 0){
        cutTrees.MarkArrayDirty();
    }
    cutTreesView = views;
}

void UCutTreesCarrierComponent::onListReceived(){
    const TArray<FS_CutTreeView> previous = cutTreesView;
    cutTreesView.Reset(cutTrees.items.Num());
    for(const FS_CutTreeItem& item : cutTrees.items){
        cutTreesView.Add(item.view);
    }
    if(UHarvestSubsystem* harvest = UHarvestSubsystem::get(this)){
        harvest->applyCutTreeViews(cutTreesView, previous);
    }
}
