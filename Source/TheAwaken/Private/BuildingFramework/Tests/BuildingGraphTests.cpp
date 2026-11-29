// Doc B01 guide BU14.3: tier-1 tests (Doc B22 3.7 "Support graph math"). Numbers in, numbers out, no world.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingFramework/BuildingGeometry.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/BuildingSupportGraph.h"

namespace BuildingGraphTestHelpers{
    FGuid addNode(FBuildingSupportGraph& graph, bool isAnchor, float falloff, float threshold, bool providesSupport = true){
        FS_BuildingSupportNode node;
        node.id = FGuid::NewGuid();
        node.isAnchor = isAnchor;
        node.falloff = falloff;
        node.collapseThreshold = threshold;
        node.providesSupport = providesSupport;
        graph.addNode(node);
        return node.id;
    }

    float scoreOf(const FBuildingSupportGraph& graph, const FGuid& id){
        const FS_BuildingSupportNode* node = graph.find(id);
        return node != nullptr ? node->score : -1.0f;
    }
}

// File-named namespace (unity-build rule): the helpers and the test classes never leak into other files.
namespace BuildingGraphTests{
using namespace BuildingGraphTestHelpers;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBuildingGraphAttachTest, "Awaken.Building.Graph.Attach", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBuildingGraphAttachTest::RunTest(const FString& Parameters){
    FBuildingSupportGraph graph;
    TArray<FGuid> changed;
    const FGuid foundation = addNode(graph, true, 10.0f, 0.0f);
    graph.computeOnAttach(foundation, changed);
    const FGuid wall = addNode(graph, false, 20.0f, 20.0f);
    graph.addEdge(foundation, wall);
    graph.computeOnAttach(wall, changed);
    TestEqual(TEXT("an Anchor is 100"), scoreOf(graph, foundation), 100.0f);
    TestEqual(TEXT("wall = 100 - its falloff"), scoreOf(graph, wall), 80.0f);
    // A brace added later (S4-F06): a second, stronger path raises a piece, never lowers it.
    const FGuid upper = addNode(graph, false, 20.0f, 20.0f);
    graph.addEdge(wall, upper);
    graph.computeOnAttach(upper, changed);
    TestEqual(TEXT("upper = 60 through the wall"), scoreOf(graph, upper), 60.0f);
    const FGuid secondAnchor = addNode(graph, true, 10.0f, 0.0f);
    graph.computeOnAttach(secondAnchor, changed);
    graph.addEdge(secondAnchor, upper);
    changed.Reset();
    graph.computeOnAttach(secondAnchor, changed);
    TestEqual(TEXT("the brace lifts upper to 80 (the strongest path counts)"), scoreOf(graph, upper), 80.0f);
    TestEqual(TEXT("the wall is untouched"), scoreOf(graph, wall), 80.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBuildingGraphThreeSupportsTest, "Awaken.Building.Graph.ThreeSupports", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBuildingGraphThreeSupportsTest::RunTest(const FString& Parameters){
    // The designer's rule (3.6, 3.12): three supports, one removed, the other two still hold it: nothing falls.
    FBuildingSupportGraph graph;
    TArray<FGuid> changed;
    TArray<FGuid> posts;
    for(int32 index = 0; index < 3; index++){
        posts.Add(addNode(graph, true, 10.0f, 0.0f));
    }
    const FGuid floor = addNode(graph, false, 25.0f, 30.0f);
    for(const FGuid& post : posts){
        graph.addEdge(post, floor);
    }
    graph.computeOnAttach(floor, changed);
    graph.removeNodeAndBeginRecompute(posts[0]);
    TestTrue(TEXT("completes"), graph.stepRecompute(MAX_int32));
    TestEqual(TEXT("still 75"), scoreOf(graph, floor), 75.0f);
    TestEqual(TEXT("nothing falls"), graph.getFallingNodes().Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBuildingGraphCutClusterTest, "Awaken.Building.Graph.CutCluster", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBuildingGraphCutClusterTest::RunTest(const FString& Parameters){
    // A95 / review B01-03: two pieces that support each other keep stale scores under a stop-when-unchanged flood.
    // Recomputing from the Anchors outward drops the floating pair to 0 and both fall.
    FBuildingSupportGraph graph;
    TArray<FGuid> changed;
    const FGuid anchor = addNode(graph, true, 10.0f, 0.0f);
    const FGuid first = addNode(graph, false, 10.0f, 5.0f);
    const FGuid second = addNode(graph, false, 10.0f, 5.0f);
    graph.addEdge(anchor, first);
    graph.addEdge(first, second);
    graph.addEdge(second, first);   // mutual support (two walls side by side)
    graph.computeOnAttach(first, changed);
    graph.computeOnAttach(second, changed);
    graph.removeNodeAndBeginRecompute(anchor);
    graph.stepRecompute(MAX_int32);
    TestEqual(TEXT("first is 0"), scoreOf(graph, first), 0.0f);
    TestEqual(TEXT("second is 0"), scoreOf(graph, second), 0.0f);
    TestEqual(TEXT("exactly the two that lost support fall"), graph.getFallingNodes().Num(), 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBuildingGraphBudgetTest, "Awaken.Building.Graph.Budget", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBuildingGraphBudgetTest::RunTest(const FString& Parameters){
    // A95: the work per frame has a limit; the result is the same as one unlimited pass.
    auto build = [](FBuildingSupportGraph& graph, TArray<FGuid>& column){
        TArray<FGuid> changed;
        column.Add(addNode(graph, true, 0.0f, 0.0f));
        const FGuid sideAnchor = addNode(graph, true, 0.0f, 0.0f);
        for(int32 index = 0; index < 6; index++){
            column.Add(addNode(graph, false, 10.0f, 25.0f));
            graph.addEdge(column[index], column[index + 1]);
            graph.computeOnAttach(column[index + 1], changed);
        }
        graph.addEdge(sideAnchor, column[3]);   // a second Anchor braces the middle
        graph.computeOnAttach(sideAnchor, changed);
    };
    FBuildingSupportGraph slow;
    FBuildingSupportGraph fast;
    TArray<FGuid> slowColumn;
    TArray<FGuid> fastColumn;
    build(slow, slowColumn);
    build(fast, fastColumn);
    slow.removeNodeAndBeginRecompute(slowColumn[0]);
    fast.removeNodeAndBeginRecompute(fastColumn[0]);
    int32 steps = 0;
    while(!slow.stepRecompute(1)){
        steps++;
    }
    fast.stepRecompute(MAX_int32);
    TestTrue(TEXT("the budget made it take several steps"), steps > 1);
    for(int32 index = 1; index < slowColumn.Num(); index++){
        TestEqual(FString::Printf(TEXT("piece %d same score"), index), scoreOf(slow, slowColumn[index]), scoreOf(fast, fastColumn[index]));
    }
    TestEqual(TEXT("same fallen count"), slow.getFallingNodes().Num(), fast.getFallingNodes().Num());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBuildingGraphLoadAndPredictTest, "Awaken.Building.Graph.LoadAndPredict", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBuildingGraphLoadAndPredictTest::RunTest(const FString& Parameters){
    FBuildingSupportGraph graph;
    TArray<FGuid> changed;
    const FGuid anchor = addNode(graph, true, 0.0f, 0.0f);
    const FGuid heavy = addNode(graph, false, 60.0f, 50.0f);   // 40 <= 50: weak
    const FGuid light = addNode(graph, false, 5.0f, 0.0f);     // held only by the heavy piece
    const FGuid ladder = addNode(graph, false, 10.0f, 0.0f, false);
    graph.addEdge(anchor, heavy);
    graph.addEdge(heavy, light);
    graph.addEdge(anchor, ladder);
    graph.addEdge(ladder, light);   // ignored: a ladder gives no support (3.15)
    graph.fullPass();
    TestEqual(TEXT("§13: a load never collapses"), graph.getFallingNodes().Num(), 0);
    TestEqual(TEXT("the ladder is a leaf"), graph.find(ladder)->supported.Num(), 0);
    // Cascade: removing the anchor drops the heavy piece AND the light one it held up.
    const TArray<FGuid> predicted = graph.predictFallingIfRemoved({anchor});
    TestTrue(TEXT("heavy falls"), predicted.Contains(heavy));
    TestTrue(TEXT("light falls with it"), predicted.Contains(light));
    TestTrue(TEXT("the graph itself is unchanged"), graph.contains(anchor));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBuildingGeometryTest, "Awaken.Building.Graph.Geometry", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBuildingGeometryTest::RunTest(const FString& Parameters){
    const FBox unit(FVector(-50.0f), FVector(50.0f));
    const FS_BuildingBox floor = FBuildingGeometry::makeBox(FTransform(FVector(0.0f, 0.0f, 50.0f)), unit);
    const FS_BuildingBox above = FBuildingGeometry::makeBox(FTransform(FVector(0.0f, 0.0f, 151.0f)), unit);
    TestTrue(TEXT("1 cm apart touches with a 2 cm tolerance"), FBuildingGeometry::intersects(floor, above, 2.0f));
    TestFalse(TEXT("does not overlap"), FBuildingGeometry::intersects(floor.shrunkBy(1.5f), above.shrunkBy(1.5f), 0.0f));
    TestTrue(TEXT("the lower one supports the upper"), FBuildingGeometry::canSupport(floor, true, above, false, 5.0f));
    TestFalse(TEXT("the upper one does not support the lower"), FBuildingGeometry::canSupport(above, true, floor, false, 5.0f));
    TestTrue(TEXT("unless the lower one hangs"), FBuildingGeometry::canSupport(above, true, floor, true, 5.0f));
    // A 45-degree box: its corner reaches 70.7 cm from its centre. At x = 125 the corner is at x = 54.3, clear of the floor's 50.
    const FS_BuildingBox turned = FBuildingGeometry::makeBox(FTransform(FRotator(0.0f, 45.0f, 0.0f), FVector(125.0f, 0.0f, 50.0f)), unit);
    TestFalse(TEXT("a 45-degree box at x = 125 is clear (gap 4.3 cm)"), FBuildingGeometry::intersects(floor, turned, 0.0f));
    const FS_BuildingBox closer = FBuildingGeometry::makeBox(FTransform(FRotator(0.0f, 45.0f, 0.0f), FVector(120.0f, 0.0f, 50.0f)), unit);
    TestTrue(TEXT("at x = 120 its corner (49.3) is inside: the separating-axis test sees it"), FBuildingGeometry::intersects(floor, closer, 0.0f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBuildingRefundAndFuelTest, "Awaken.Building.Rules.RefundRepairFuel", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FBuildingRefundAndFuelTest::RunTest(const FString& Parameters){
    const TArray<FS_BuildMaterialCost> manual = UBuildingSubsystem::computeRefund({FS_BuildMaterialCost{TEXT("Stick"), 3}}, false, 100.0f, 0.5f);
    TestTrue(TEXT("manual refunds everything"), manual.Num() == 1 && manual[0].quantity == 3);
    const TArray<FS_BuildMaterialCost> blueprint = UBuildingSubsystem::computeRefund({FS_BuildMaterialCost{TEXT("Log"), 5}, FS_BuildMaterialCost{TEXT("Stick"), 1}}, true, 100.0f, 0.5f);
    TestTrue(TEXT("blueprint refunds half, rounded down per line; a line of 1 refunds 0 (S4-F20)"), blueprint.Num() == 1 && blueprint[0].itemId == TEXT("Log") && blueprint[0].quantity == 2);
    FS_StructureRefundRecord ledger;
    const TArray<FS_BuildMaterialCost> firstBeam = UBuildingSubsystem::computeStructureRefund(ledger, {FS_BuildMaterialCost{TEXT("Log"), 1}}, 0.5f);
    const TArray<FS_BuildMaterialCost> secondBeam = UBuildingSubsystem::computeStructureRefund(ledger, {FS_BuildMaterialCost{TEXT("Log"), 1}}, 0.5f);
    TestEqual(TEXT("BD37: the first one-log beam gives nothing back yet"), firstBeam.Num(), 0);
    TestTrue(TEXT("BD37: the second gives one log: half of the structure's two"), secondBeam.Num() == 1 && secondBeam[0].quantity == 1);
    const TArray<FS_BuildMaterialCost> repair = UBuildingSubsystem::computeRepairCost({FS_BuildMaterialCost{TEXT("Stick"), 4}}, 0.5f, 0.5f);
    TestTrue(TEXT("repair of half the durability costs a quarter"), repair.Num() == 1 && repair[0].quantity == 1);
    TestEqual(TEXT("fuel burns with game time"), UBuildingSubsystem::computeFuelRemaining(true, true, 100.0f, 1000, 1060), 40.0f);
    TestEqual(TEXT("never below zero"), UBuildingSubsystem::computeFuelRemaining(true, true, 100.0f, 1000, 1200), 0.0f);
    TestEqual(TEXT("an unlit fire keeps its fuel"), UBuildingSubsystem::computeFuelRemaining(false, true, 100.0f, 1000, 5000), 100.0f);
    return true;
}

}   // namespace BuildingGraphTests

#endif
