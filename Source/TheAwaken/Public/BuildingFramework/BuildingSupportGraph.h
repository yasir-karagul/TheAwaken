#pragma once

#include "CoreMinimal.h"

// One node of the support graph. Plain data: the subsystem builds it from a record and its definition (3.14).
struct THEAWAKEN_API FS_BuildingSupportNode{
    FGuid id;
    // A source of the graph, scored 100: an Anchor (3.2) or any piece resting on terrain (3.12, BD35).
    bool isAnchor = false;
    // False for a ladder and a climbing rope (3.15): a leaf.
    bool providesSupport = true;
    // The piece's own IntegrityFalloffPerHop (BD6). Never negative (data check).
    float falloff = 0.0f;
    float collapseThreshold = 0.0f;
    float score = 0.0f;
    // Parents (the pieces that hold this one up) and children (the pieces it holds up).
    TArray<FGuid> supporters;
    TArray<FGuid> supported;
};

// B01 3.2, 3.3, 10.2 as pure logic: no world, no actors, no Unreal objects. The tests call it directly (Doc B22 3.7 tier 1).
class THEAWAKEN_API FBuildingSupportGraph{
public:
    static constexpr float anchorScore = 100.0f;
    static constexpr float scoreEpsilon = 0.001f;

    void reset();
    int32 num() const;
    bool contains(const FGuid& id) const;
    const FS_BuildingSupportNode* find(const FGuid& id) const;
    const TMap<FGuid, FS_BuildingSupportNode>& getNodes() const;

    // Adds a node with no edges (its edge lists are cleared). Replaces a node with the same id.
    void addNode(const FS_BuildingSupportNode& node);
    // supporterId holds up supportedId. Ignored when either is missing, when both are the same, when the supporter gives no
    // support or when the edge exists already.
    void addEdge(const FGuid& supporterId, const FGuid& supportedId);

    // The score a node gets from its current supporters alone. Used by the placement check (BD7) and by computeOnAttach.
    float evaluateScore(const FGuid& id) const;
    // 3.3 On Attach. Sets the node's own score, then raises (never lowers) what it supports (A103 S4-F06).
    // changed receives every node whose score went up, the attached node first.
    void computeOnAttach(const FGuid& id, TArray<FGuid>& changed);

    // 3.3 On Detach/Destroy, part 1: removes the nodes and their edges and starts ONE recompute from their former children.
    // A recompute that is still running is finished first, so two cuts never interleave: the caller reads its results before.
    void removeNodesAndBeginRecompute(const TArray<FGuid>& ids);
    void removeNodeAndBeginRecompute(const FGuid& id){
        removeNodesAndBeginRecompute(TArray<FGuid>{id});
    }
    // Part 2. Settles up to budget nodes. True when the recompute is complete (also true when none is running).
    bool stepRecompute(int32 budget);
    bool isRecomputing() const;
    // Valid once the recompute is complete, until the next one begins.
    const TArray<FGuid>& getChangedScores() const;
    const TArray<FGuid>& getFallingNodes() const;

    // §13: one global pass from every Anchor. Never reports anything as falling (A103 S4-F05).
    void fullPass();

    // 3.6 S4-F03: which nodes would fall, cascades included, if these were removed. The graph itself is not changed.
    TArray<FGuid> predictFallingIfRemoved(const TArray<FGuid>& removedIds) const;

private:
    struct FCandidate{
        float score = 0.0f;
        FGuid id;
    };

    void beginRecompute(const TArray<FGuid>& origins);
    void pushCandidate(float score, const FGuid& id);
    void finishRecompute();

    TMap<FGuid, FS_BuildingSupportNode> nodes;

    // ---- recompute state ----
    bool recomputing = false;
    TSet<FGuid> region;
    TSet<FGuid> settled;
    TMap<FGuid, float> oldScores;
    TMap<FGuid, float> bestCandidates;
    TArray<FCandidate> heap;
    TArray<FGuid> changedScores;
    TArray<FGuid> fallingNodes;
};
