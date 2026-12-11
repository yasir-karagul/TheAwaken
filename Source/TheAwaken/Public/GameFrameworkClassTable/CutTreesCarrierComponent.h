#pragma once
#include "Components/ActorComponent.h"
#include "Net/Serialization/FastArraySerializer.h"
#include "HarvestCorpseFramework/01Structs/S_HarvestCorpseFramework.h"
#include "CutTreesCarrierComponent.generated.h"

// FIX-17 (OPT-CLS-003): one replicated entry per cut tree. A cut or a regrowth stage sends only the trees that changed, never the whole
// list (which grows with every tree cut since the world began), and a client applies only what arrived.
USTRUCT()
struct FS_CutTreeItem : public FFastArraySerializerItem{
    GENERATED_BODY()

    UPROPERTY() FS_CutTreeView view;
};

USTRUCT()
struct FS_CutTreeList : public FFastArraySerializer{
    GENERATED_BODY()

    UPROPERTY() TArray<FS_CutTreeItem> items;

    // Client: runs once after each batch of changes has arrived. Not a UPROPERTY, so it never replicates.
    FSimpleDelegate onReceived;

    bool NetDeltaSerialize(FNetDeltaSerializeInfo& deltaParameters){
        return FFastArraySerializer::FastArrayDeltaSerialize<FS_CutTreeItem, FS_CutTreeList>(items, deltaParameters, *this);
    }

    void PostReplicatedReceive(const FFastArraySerializer::FPostReplicatedReceiveParameters& parameters){
        onReceived.ExecuteIfBound();
    }
};

template<>
struct TStructOpsTypeTraits<FS_CutTreeList> : public TStructOpsTypeTraitsBase2<FS_CutTreeList>{
    enum{
        WithNetDeltaSerializer = true
    };
};

// Doc B19: "Cut trees — which trees are cut, so clients show them correctly (Doc B08 3.6)". Doc02 19.1: the one replicated carrier
// of this shared world state. The host's UHarvestSubsystem writes it; every client re-applies the tree actors (HD22).
UCLASS(ClassGroup=(Awaken), meta=(BlueprintSpawnableComponent))
class THEAWAKEN_API UCutTreesCarrierComponent : public UActorComponent{
    GENERATED_BODY()
public:
    UCutTreesCarrierComponent();

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;

    // Host. Makes the replicated list equal to views and marks only the trees that changed.
    void setCutTrees(const TArray<FS_CutTreeView>& views);
    // The list as plain views (the host's last set, or a client's last received).
    const TArray<FS_CutTreeView>& getCutTrees() const{
        return cutTreesView;
    }

protected:
    // COND_None: every client, late joiners included, needs the whole list (Doc02 19.1). The delta carries only what changed.
    UPROPERTY(Replicated)
    FS_CutTreeList cutTrees;

    // Not replicated: the plain views, rebuilt from the list.
    TArray<FS_CutTreeView> cutTreesView;

    void onListReceived();
};
