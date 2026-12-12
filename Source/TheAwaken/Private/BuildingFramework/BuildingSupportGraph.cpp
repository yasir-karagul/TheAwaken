#include "BuildingFramework/BuildingSupportGraph.h"

namespace{
    // Highest score on top (Unreal's heap keeps the element for which the predicate is true first).
    struct FHigherScoreFirst{
        template<typename CandidateType>
        bool operator()(const CandidateType& first, const CandidateType& second) const{
            return first.score > second.score;
        }
    };
}

void FBuildingSupportGraph::reset(){
    nodes.Reset();
    recomputing = false;
    region.Reset();
    settled.Reset();
    oldScores.Reset();
    bestCandidates.Reset();
    heap.Reset();
    changedScores.Reset();
    fallingNodes.Reset();
}

int32 FBuildingSupportGraph::num() const{
    return nodes.Num();
}

bool FBuildingSupportGraph::contains(const FGuid& id) const{
    return nodes.Contains(id);
}

const FS_BuildingSupportNode* FBuildingSupportGraph::find(const FGuid& id) const{
    return nodes.Find(id);
}

const TMap<FGuid, FS_BuildingSupportNode>& FBuildingSupportGraph::getNodes() const{
    return nodes;
}

void FBuildingSupportGraph::addNode(const FS_BuildingSupportNode& node){
    FS_BuildingSupportNode copy = node;
    copy.supporters.Reset();
    copy.supported.Reset();
    if(copy.isAnchor){
        copy.score = anchorScore;
    }
    nodes.Add(copy.id, copy);
}

void FBuildingSupportGraph::addEdge(const FGuid& supporterId, const FGuid& supportedId){
    if(supporterId == supportedId){
        return;
    }
    FS_BuildingSupportNode* supporter = nodes.Find(supporterId);
    FS_BuildingSupportNode* supported = nodes.Find(supportedId);
    if(supporter == nullptr || supported == nullptr || !supporter->providesSupport){
        return;
    }
    supporter->supported.AddUnique(supportedId);
    supported->supporters.AddUnique(supporterId);
}

float FBuildingSupportGraph::evaluateScore(const FGuid& id) const{
    const FS_BuildingSupportNode* node = nodes.Find(id);
    if(node == nullptr){
        return 0.0f;
    }
    if(node->isAnchor){
        return anchorScore;
    }
    float best = 0.0f;
    for(const FGuid& supporterId : node->supporters){
        const FS_BuildingSupportNode* supporter = nodes.Find(supporterId);
        if(supporter != nullptr && supporter->providesSupport){
            best = FMath::Max(best, supporter->score - node->falloff);   // the strongest path counts (3.12)
        }
    }
    return best;
}

void FBuildingSupportGraph::computeOnAttach(const FGuid& id, TArray<FGuid>& changed){
    // The caller finishes a running recompute first (UBuildingSubsystem::flushIntegrity): its region reads 0 until settled.
    ensureMsgf(!recomputing, TEXT("computeOnAttach during a recompute: finish it first"));
    FS_BuildingSupportNode* node = nodes.Find(id);
    if(node == nullptr){
        return;
    }
    node->score = evaluateScore(id);
    changed.AddUnique(id);

    TArray<FCandidate> raiseHeap;
    raiseHeap.HeapPush(FCandidate{node->score, id}, FHigherScoreFirst());
    while(raiseHeap.Num() > 0){
        FCandidate current;
        raiseHeap.HeapPop(current, FHigherScoreFirst());
        const FS_BuildingSupportNode* currentNode = nodes.Find(current.id);
        if(currentNode == nullptr || !currentNode->providesSupport || current.score + scoreEpsilon < currentNode->score){
            continue;   // gone, a leaf, or an older entry for a node that has risen since
        }
        for(const FGuid& childId : currentNode->supported){
            FS_BuildingSupportNode* child = nodes.Find(childId);
            if(child == nullptr || child->isAnchor){
                continue;
            }
            const float candidate = currentNode->score - child->falloff;
            if(candidate > child->score + scoreEpsilon){
                child->score = candidate;   // only ever up (3.3)
                changed.AddUnique(childId);
                raiseHeap.HeapPush(FCandidate{candidate, childId}, FHigherScoreFirst());
            }
        }
    }
}

void FBuildingSupportGraph::removeNodesAndBeginRecompute(const TArray<FGuid>& ids){
    if(recomputing){
        stepRecompute(MAX_int32);   // never interleave two cuts
    }
    TSet<FGuid> removedIds;
    TArray<FGuid> formerChildren;
    for(const FGuid& id : ids){
        FS_BuildingSupportNode* node = nodes.Find(id);
        if(node == nullptr){
            continue;
        }
        removedIds.Add(id);
        for(const FGuid& supporterId : node->supporters){
            if(FS_BuildingSupportNode* supporter = nodes.Find(supporterId)){
                supporter->supported.Remove(id);
            }
        }
        for(const FGuid& childId : node->supported){
            if(FS_BuildingSupportNode* child = nodes.Find(childId)){
                child->supporters.Remove(id);
            }
            formerChildren.AddUnique(childId);
        }
        nodes.Remove(id);
    }
    formerChildren.RemoveAll([&removedIds](const FGuid& childId){
        return removedIds.Contains(childId);
    });
    beginRecompute(formerChildren);
}

void FBuildingSupportGraph::pushCandidate(float score, const FGuid& id){
    const float* best = bestCandidates.Find(id);
    if(best != nullptr && *best >= score){
        return;
    }
    bestCandidates.Add(id, score);
    heap.HeapPush(FCandidate{score, id}, FHigherScoreFirst());
}

void FBuildingSupportGraph::beginRecompute(const TArray<FGuid>& origins){
    region.Reset();
    settled.Reset();
    oldScores.Reset();
    bestCandidates.Reset();
    heap.Reset();
    changedScores.Reset();
    fallingNodes.Reset();

    // 1. The region: everything reachable from the origins through support edges (3.3, A95). It does not grow through an
    // Anchor that is not an origin: an Anchor's score cannot change, and a child that depends on the cut is reached through
    // that other supporter anyway (if any of its supporters is in the region, the edge brings it in).
    const TSet<FGuid> originSet(origins);
    TArray<FGuid> stack;
    for(const FGuid& origin : origins){
        if(nodes.Contains(origin)){
            stack.Add(origin);
        }
    }
    while(stack.Num() > 0){
        const FGuid current = stack.Pop(EAllowShrinking::No);
        if(region.Contains(current)){
            continue;
        }
        region.Add(current);
        const FS_BuildingSupportNode& currentNode = nodes[current];
        if(currentNode.isAnchor && !originSet.Contains(current)){
            continue;
        }
        for(const FGuid& childId : currentNode.supported){
            if(!region.Contains(childId)){
                stack.Add(childId);
            }
        }
    }

    // 2. Unknown scores. Anchors seed themselves at 100; supporters outside the region keep valid scores and seed their children.
    for(const FGuid& id : region){
        FS_BuildingSupportNode& node = nodes[id];
        oldScores.Add(id, node.score);
        if(node.isAnchor){
            node.score = anchorScore;
            pushCandidate(anchorScore, id);
            continue;
        }
        node.score = 0.0f;
        for(const FGuid& supporterId : node.supporters){
            if(region.Contains(supporterId)){
                continue;
            }
            const FS_BuildingSupportNode* supporter = nodes.Find(supporterId);
            if(supporter != nullptr && supporter->providesSupport){
                const float candidate = supporter->score - node.falloff;
                if(candidate > 0.0f){
                    pushCandidate(candidate, id);
                }
            }
        }
    }
    recomputing = true;
}

bool FBuildingSupportGraph::stepRecompute(int32 budget){
    if(!recomputing){
        return true;
    }
    while(heap.Num() > 0 && budget > 0){
        FCandidate current;
        heap.HeapPop(current, FHigherScoreFirst());
        if(settled.Contains(current.id)){
            continue;
        }
        FS_BuildingSupportNode* node = nodes.Find(current.id);
        if(node == nullptr){
            continue;
        }
        settled.Add(current.id);
        node->score = node->isAnchor ? anchorScore : current.score;   // highest first: this is its best path (3.2)
        budget--;
        if(!node->providesSupport){
            continue;
        }
        for(const FGuid& childId : node->supported){
            if(!region.Contains(childId) || settled.Contains(childId)){
                continue;
            }
            const FS_BuildingSupportNode& child = nodes[childId];
            const float candidate = node->score - child.falloff;
            if(candidate > 0.0f){
                pushCandidate(candidate, childId);
            }
        }
    }
    if(heap.Num() == 0){
        finishRecompute();
        return true;
    }
    return false;
}

void FBuildingSupportGraph::finishRecompute(){
    for(const FGuid& id : region){
        FS_BuildingSupportNode* node = nodes.Find(id);
        if(node == nullptr){
            continue;
        }
        if(!settled.Contains(id)){
            node->score = 0.0f;   // no Anchor reaches it: a floating cluster (the cut-cluster case of A95)
        }
        const float* oldScore = oldScores.Find(id);
        if(oldScore == nullptr || FMath::Abs(*oldScore - node->score) > scoreEpsilon){
            changedScores.Add(id);
        }
        if(!node->isAnchor && node->score <= node->collapseThreshold){
            fallingNodes.Add(id);   // decided after the full pass (10.2), collapsed by the caller
        }
    }
    recomputing = false;
    heap.Reset();
}

bool FBuildingSupportGraph::isRecomputing() const{
    return recomputing;
}

const TArray<FGuid>& FBuildingSupportGraph::getChangedScores() const{
    return changedScores;
}

const TArray<FGuid>& FBuildingSupportGraph::getFallingNodes() const{
    return fallingNodes;
}

void FBuildingSupportGraph::fullPass(){
    if(recomputing){
        stepRecompute(MAX_int32);
    }
    TArray<FGuid> everyId;
    nodes.GetKeys(everyId);
    beginRecompute(everyId);
    stepRecompute(MAX_int32);
    fallingNodes.Reset();   // never collapse at load: a weak piece stands until the next detach near it (A103 S4-F05)
}

TArray<FGuid> FBuildingSupportGraph::predictFallingIfRemoved(const TArray<FGuid>& removedIds) const{
    // FIX-13 (OPT-BLD-002): a cascade can only reach pieces connected to the removed ones, and their scores depend only on that connected
    // group (its anchors are inside it). So only that group is copied, not every placed piece of every base in the world. While a
    // recompute is still running the scores are not final, so the whole graph is copied and finished as before.
    FBuildingSupportGraph copy;
    if(recomputing){
        copy = *this;
        copy.stepRecompute(MAX_int32);
    }else{
        TArray<FGuid> stack = removedIds;
        while(stack.Num() > 0){
            const FGuid id = stack.Pop(EAllowShrinking::No);
            if(copy.nodes.Contains(id)){
                continue;
            }
            const FS_BuildingSupportNode* node = nodes.Find(id);
            if(node == nullptr){
                continue;
            }
            copy.nodes.Add(id, *node);
            stack.Append(node->supporters);
            stack.Append(node->supported);
        }
    }
    TArray<FGuid> result;
    TArray<FGuid> batch = removedIds;
    while(batch.Num() > 0){
        copy.removeNodesAndBeginRecompute(batch);
        copy.stepRecompute(MAX_int32);
        batch.Reset();
        for(const FGuid& fallen : copy.getFallingNodes()){
            if(!removedIds.Contains(fallen) && !result.Contains(fallen)){
                result.Add(fallen);
                batch.Add(fallen);   // the cascade: a fallen piece stops holding up others
            }
        }
    }
    return result;
}
