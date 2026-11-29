#pragma once
#include "Components/ActorComponent.h"
#include "HarvestCorpseFramework/01Structs/S_HarvestCorpseFramework.h"
#include "CutTreesCarrierComponent.generated.h"

// Doc B19: "Cut trees — which trees are cut, so clients show them correctly (Doc B08 3.6)". Doc02 19.1: the one replicated carrier
// of this shared world state. The host's UHarvestSubsystem writes it; every client's OnRep re-applies the tree actors (HD22).
UCLASS(ClassGroup=(Awaken), meta=(BlueprintSpawnableComponent))
class THEAWAKEN_API UCutTreesCarrierComponent : public UActorComponent{
    GENERATED_BODY()
public:
    UCutTreesCarrierComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // Host.
    void setCutTrees(const TArray<FS_CutTreeView>& views);
    const TArray<FS_CutTreeView>& getCutTrees() const{
        return cutTrees;
    }

protected:
    // COND_None: every client, late joiners included, needs the whole list (Doc02 19.1).
    UPROPERTY(ReplicatedUsing = OnRep_cutTrees)
    TArray<FS_CutTreeView> cutTrees;

    UFUNCTION()
    void OnRep_cutTrees(const TArray<FS_CutTreeView>& previous);
};
