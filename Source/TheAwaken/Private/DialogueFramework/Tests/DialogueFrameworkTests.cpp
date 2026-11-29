// Private/DialogueFramework/Tests/DialogueFrameworkTests.cpp
// Run: Automation RunTests Awaken.Dialogue
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "DialogueFramework/DA_DialogueTree.h"
#include "DialogueFramework/DialogueComponent.h"
#include "DialogueFramework/DialogueRules.h"
#include "DialogueFramework/DialogueSaveParticipant.h"
#include "DialogueFramework/DialogueTreeValidator.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ProgressionFramework/ProgressionComponent.h"
#include "ProgressionFramework/02Tags/T_ProgressionFramework.h"
#include "UObject/Package.h"

namespace{
    FS_DialogueNode makeNode(FName id, FName textKey, FName next = NAME_None){
        FS_DialogueNode node;
        node.nodeId = id;
        node.textKey = textKey;
        node.nextNodeId = next;
        return node;
    }

    FS_DialogueResponse makeResponse(FName id, FName target){
        FS_DialogueResponse response;
        response.responseId = id;
        response.textKey = FName(TEXT("Dialogue.T.R"));
        response.targetNodeId = target;
        return response;
    }

    UDA_DialogueTree* makeTree(){
        UDA_DialogueTree* tree = NewObject<UDA_DialogueTree>(GetTransientPackage());
        tree->treeId = TEXT("T");
        return tree;
    }

    int32 countOf(const TArray<FDialogueFinding>& findings, bool isError){
        int32 total = 0;
        for(const FDialogueFinding& finding : findings){
            if(finding.isError == isError){
                total++;
            }
        }
        return total;
    }

    TArray<FDialogueFinding> validateTree(const UDA_DialogueTree& tree, int32 maxNodes = 200, bool tagsAreGrantable = true){
        TArray<FDialogueFinding> findings;
        const TFunction<bool(FName)> keyExists = [](FName key){
            return true;   // every key has text: the String Table is not under test here
        };
        const TFunction<bool(const FGameplayTag&)> isGrantable = [tagsAreGrantable](const FGameplayTag& tag){
            return tagsAreGrantable;   // Progression's real rule is tested below, on its own
        };
        const TFunction<bool(const FGameplayTag&, FName&)> noVoiceCheck;
        FDialogueTreeValidator::validate(tree, maxNodes, keyExists, isGrantable, noVoiceCheck, findings);
        return findings;
    }

    bool isTag(const FGameplayTag& actual, const FNativeGameplayTag& expected){
        return actual == expected.GetTag();
    }
}

// ---- The start checks: fixed order, first failure wins, each check gives its own tag (3.3a) ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDialogueStartChecksTest, "Awaken.Dialogue.StartChecks", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDialogueStartChecksTest::RunTest(const FString& parameters){
    FGameplayTag reason;
    FDialogueStartProbe empty;
    TestTrue(TEXT("a probe with nothing set passes"), FDialogueRules::validateStart(empty, reason));

    auto failing = [](){
        return false;
    };
    {
        FDialogueStartProbe probe;
        probe.hasTreeAndAlive = failing;
        TestFalse(TEXT("no tree or dead refuses"), FDialogueRules::validateStart(probe, reason));
        TestTrue(TEXT("with NotAllowedInState"), isTag(reason, T_Interaction_FailReason_NotAllowedInState));
    }
    {
        FDialogueStartProbe probe;
        probe.whoAllows = failing;
        FDialogueRules::validateStart(probe, reason);
        TestTrue(TEXT("a guest at a HostOnly tree gives HostOnly"), isTag(reason, T_Interaction_FailReason_HostOnly));
    }
    {
        FDialogueStartProbe probe;
        probe.lockFree = failing;
        FDialogueRules::validateStart(probe, reason);
        TestTrue(TEXT("a held lock gives Busy"), isTag(reason, T_Interaction_FailReason_Busy));
    }
    {
        FDialogueStartProbe probe;
        probe.playerStateAllows = failing;
        FDialogueRules::validateStart(probe, reason);
        TestTrue(TEXT("a Downed, scene-locked or talking player gives NotAllowedInState"), isTag(reason, T_Interaction_FailReason_NotAllowedInState));
    }
    {
        FDialogueStartProbe probe;
        probe.notHunted = failing;
        FDialogueRules::validateStart(probe, reason);
        TestTrue(TEXT("a hunted player gives EnemyAware"), isTag(reason, T_Interaction_FailReason_EnemyAware));
    }
    {
        FDialogueStartProbe probe;
        probe.cooldownPassed = failing;
        FDialogueRules::validateStart(probe, reason);
        TestTrue(TEXT("a cooldown gives Cooldown"), isTag(reason, T_Interaction_FailReason_Cooldown));
    }
    {
        FDialogueStartProbe probe;
        probe.handsFree = failing;
        FDialogueRules::validateStart(probe, reason);
        TestTrue(TEXT("a carried item gives HandsFull"), isTag(reason, T_Interaction_FailReason_HandsFull));
    }
    {
        // Order: Busy comes before Cooldown. And the later check is never evaluated after a failure (lazy).
        int32 cooldownCalls = 0;
        FDialogueStartProbe probe;
        probe.lockFree = failing;
        probe.cooldownPassed = [&cooldownCalls](){
            cooldownCalls++;
            return false;
        };
        FDialogueRules::validateStart(probe, reason);
        TestTrue(TEXT("first failure wins: Busy before Cooldown"), isTag(reason, T_Interaction_FailReason_Busy));
        TestEqual(TEXT("a check after the failure is not evaluated"), cooldownCalls, 0);
    }
    return true;
}

// ---- Who, cooldown: inclusive limits (Doc02 19.9) ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDialogueLimitsTest, "Awaken.Dialogue.Limits", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDialogueLimitsTest::RunTest(const FString& parameters){
    TestTrue(TEXT("Anyone allows a guest"), FDialogueRules::whoAllows(E_DialogueWho::Anyone, false));
    TestFalse(TEXT("HostOnly refuses a guest"), FDialogueRules::whoAllows(E_DialogueWho::HostOnly, false));
    TestTrue(TEXT("HostOnly allows the host"), FDialogueRules::whoAllows(E_DialogueWho::HostOnly, true));

    TestTrue(TEXT("exactly the cooldown later is allowed"), FDialogueRules::isCooldownOver(10.0, 5.0, 5.0f));
    TestFalse(TEXT("one millisecond earlier is not"), FDialogueRules::isCooldownOver(9.999, 5.0, 5.0f));
    TestTrue(TEXT("no earlier conversation means no cooldown"), FDialogueRules::isCooldownOver(1.0, -1.0e9, 5.0f));
    return true;
}

// ---- Steps: last line rule, responses, hubs (3.4) ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDialogueStepsTest, "Awaken.Dialogue.Steps", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDialogueStepsTest::RunTest(const FString& parameters){
    FName next;
    const FS_DialogueNode empty = makeNode(TEXT("E"), NAME_None);
    TestTrue(TEXT("no line, no voice, no responses, no next is an end node"), FDialogueRules::isEndNode(empty));

    const FS_DialogueNode lastLine = makeNode(TEXT("L"), TEXT("Dialogue.T.L"));
    TestFalse(TEXT("a node with a line is never an end node: a last line is never skipped"), FDialogueRules::isEndNode(lastLine));
    TestTrue(TEXT("it has a last press"), FDialogueRules::hasLastPress(lastLine));
    TestTrue(TEXT("one press ends it"), FDialogueRules::resolveAdvance(lastLine, next) == E_DialogueStepKind::End);

    const FS_DialogueNode chain = makeNode(TEXT("A"), TEXT("Dialogue.T.A"), TEXT("B"));
    TestTrue(TEXT("a next node shows it"), FDialogueRules::resolveAdvance(chain, next) == E_DialogueStepKind::ShowNode && next == TEXT("B"));
    TestFalse(TEXT("a node with a next node has no last press"), FDialogueRules::hasLastPress(chain));

    FS_DialogueNode choice = makeNode(TEXT("C"), TEXT("Dialogue.T.C"));
    choice.responses.Add(makeResponse(TEXT("Go"), TEXT("B")));
    choice.responses.Add(makeResponse(TEXT("Bye"), NAME_None));
    TestTrue(TEXT("a press on a node with responses is invalid: the player must choose"), FDialogueRules::resolveAdvance(choice, next) == E_DialogueStepKind::Invalid);
    TestTrue(TEXT("a response shows its target"), FDialogueRules::resolveChoice(choice, TEXT("Go"), next) == E_DialogueStepKind::ShowNode && next == TEXT("B"));
    TestTrue(TEXT("a response with no target ends"), FDialogueRules::resolveChoice(choice, TEXT("Bye"), next) == E_DialogueStepKind::End);
    TestTrue(TEXT("an unknown response id is invalid (the host refuses it)"), FDialogueRules::resolveChoice(choice, TEXT("Nope"), next) == E_DialogueStepKind::Invalid);

    const FS_DialoguePresentation view = FDialogueRules::buildPresentation(TEXT("T"), FGuid::NewGuid(), choice);
    TestTrue(TEXT("the snapshot is open and carries both responses"), view.isOpen && view.responses.Num() == 2 && !view.hasLastPress);
    return true;
}

// ---- The tree validator (3.10) ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDialogueValidatorTest, "Awaken.Dialogue.Validator", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDialogueValidatorTest::RunTest(const FString& parameters){
    // A good tree: Hello -> (Teach -> Last) or end. No errors, no warnings.
    UDA_DialogueTree* good = makeTree();
    good->entryNodeId = TEXT("Hello");
    FS_DialogueNode hello = makeNode(TEXT("Hello"), TEXT("Dialogue.T.Hello"));
    hello.responses.Add(makeResponse(TEXT("Teach"), TEXT("Last")));
    hello.responses.Add(makeResponse(TEXT("Bye"), NAME_None));
    good->nodes.Add(hello);
    good->nodes.Add(makeNode(TEXT("Last"), TEXT("Dialogue.T.Last")));
    const TArray<FDialogueFinding> goodFindings = validateTree(*good);
    TestEqual(TEXT("a good tree has no errors"), countOf(goodFindings, true), 0);
    TestEqual(TEXT("and no warnings"), countOf(goodFindings, false), 0);

    // Duplicate node id.
    UDA_DialogueTree* duplicate = makeTree();
    duplicate->entryNodeId = TEXT("A");
    duplicate->nodes.Add(makeNode(TEXT("A"), TEXT("Dialogue.T.A")));
    duplicate->nodes.Add(makeNode(TEXT("A"), TEXT("Dialogue.T.A2")));
    TestTrue(TEXT("a duplicate nodeId is an error"), countOf(validateTree(*duplicate), true) > 0);

    // A response that points to a node that does not exist.
    UDA_DialogueTree* missing = makeTree();
    missing->entryNodeId = TEXT("A");
    FS_DialogueNode a = makeNode(TEXT("A"), TEXT("Dialogue.T.A"));
    a.responses.Add(makeResponse(TEXT("Go"), TEXT("Ghost")));
    missing->nodes.Add(a);
    TestTrue(TEXT("a target that does not exist is an error"), countOf(validateTree(*missing), true) > 0);

    // A hub that can never finish: A <-> B, no end.
    UDA_DialogueTree* hub = makeTree();
    hub->entryNodeId = TEXT("A");
    FS_DialogueNode hubA = makeNode(TEXT("A"), TEXT("Dialogue.T.A"));
    hubA.responses.Add(makeResponse(TEXT("ToB"), TEXT("B")));
    FS_DialogueNode hubB = makeNode(TEXT("B"), TEXT("Dialogue.T.B"));
    hubB.responses.Add(makeResponse(TEXT("ToA"), TEXT("A")));
    hub->nodes.Add(hubA);
    hub->nodes.Add(hubB);
    TestTrue(TEXT("a hub with no path to an end is an error"), countOf(validateTree(*hub), true) >= 2);
    // The same hub with one response that ends is fine.
    hubB.responses.Add(makeResponse(TEXT("Leave"), NAME_None));
    hub->nodes[1] = hubB;
    TestEqual(TEXT("one ending response fixes the hub"), countOf(validateTree(*hub), true), 0);

    // A Story tag on a tree that is not HostOnly.
    UDA_DialogueTree* story = makeTree();
    story->entryNodeId = TEXT("A");
    FS_DialogueNode storyNode = makeNode(TEXT("A"), TEXT("Dialogue.T.A"));
    storyNode.onReachedUnlockTag = T_Progression_Story_Complete.GetTag();
    story->nodes.Add(storyNode);
    TestTrue(TEXT("a Story grant on an Anyone tree is an error"), countOf(validateTree(*story), true) > 0);
    story->whoCanTalk = E_DialogueWho::HostOnly;
    TestEqual(TEXT("the same tree HostOnly is fine"), countOf(validateTree(*story), true), 0);

    // A tag Progression refuses at runtime is an error even when it sits below Progression (F3).
    TestTrue(TEXT("a tag Progression cannot grant is an error"), countOf(validateTree(*story, 200, false), true) > 0);

    // The real rule, so the callback and the host cannot drift apart.
    TestFalse(TEXT("a root is not grantable"), UProgressionComponent::isGrantableTag(T_Progression_Story.GetTag()));
    TestTrue(TEXT("a Story leaf is grantable"), UProgressionComponent::isGrantableTag(T_Progression_Story_Complete.GetTag()));
    TestFalse(TEXT("an unset tag is not grantable"), UProgressionComponent::isGrantableTag(FGameplayTag()));

    // An empty text key on a node that has responses (only an end node may have none).
    UDA_DialogueTree* noKey = makeTree();
    noKey->entryNodeId = TEXT("A");
    FS_DialogueNode noKeyNode = makeNode(TEXT("A"), NAME_None);
    noKeyNode.responses.Add(makeResponse(TEXT("Bye"), NAME_None));
    noKey->nodes.Add(noKeyNode);
    TestTrue(TEXT("an empty key on a node with responses is an error"), countOf(validateTree(*noKey), true) > 0);

    // Too many nodes (a data value).
    TestTrue(TEXT("more nodes than the limit is an error"), countOf(validateTree(*good, 1), true) > 0);

    // Warnings only: an unreachable node, and an entry node that is an end node.
    UDA_DialogueTree* island = makeTree();
    island->entryNodeId = TEXT("A");
    island->nodes.Add(makeNode(TEXT("A"), TEXT("Dialogue.T.A")));
    island->nodes.Add(makeNode(TEXT("Island"), TEXT("Dialogue.T.Island")));
    const TArray<FDialogueFinding> islandFindings = validateTree(*island);
    TestEqual(TEXT("an unreachable node is no error"), countOf(islandFindings, true), 0);
    TestEqual(TEXT("it is one warning"), countOf(islandFindings, false), 1);
    return true;
}

// ---- Every end cause has its own valid tag (3.6) ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDialogueEndReasonTagsTest, "Awaken.Dialogue.EndReasonTags", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDialogueEndReasonTagsTest::RunTest(const FString& parameters){
    TSet<FGameplayTag> seen;
    const int32 lastValue = static_cast<int32>(E_DialogueEndReason::SceneTookNPC);   // keep this the LAST enum value
    for(int32 value = 0; value <= lastValue; value++){
        const FGameplayTag tag = UDialogueComponent::endReasonTag(static_cast<E_DialogueEndReason>(value));
        TestTrue(FString::Printf(TEXT("end cause %d has a valid tag"), value), tag.IsValid());
        TestFalse(FString::Printf(TEXT("end cause %d has its own tag"), value), seen.Contains(tag));
        seen.Add(tag);
    }
    TestEqual(TEXT("nine causes, nine tags"), seen.Num(), 9);
    return true;
}

// ---- The seen set: new, again, snapshot, restore, order (3.8) ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDialogueSeenSetTest, "Awaken.Dialogue.SeenSet", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDialogueSeenSetTest::RunTest(const FString& parameters){
    UDialogueSaveParticipant* seen = NewObject<UDialogueSaveParticipant>(GetTransientPackage());
    const FGuid npcA = FGuid::NewGuid();
    const FGuid npcB = FGuid::NewGuid();

    TestTrue(TEXT("a new node is new"), seen->markSeen(npcA, TEXT("Hello")));
    TestFalse(TEXT("the same node again is not new"), seen->markSeen(npcA, TEXT("Hello")));
    TestTrue(TEXT("the same node of another NPC is new (the key is NPC id plus node id)"), seen->markSeen(npcB, TEXT("Hello")));
    TestFalse(TEXT("an invalid id is refused"), seen->markSeen(FGuid(), TEXT("Hello")));
    TestFalse(TEXT("an empty node name is refused"), seen->markSeen(npcA, NAME_None));
    TestEqual(TEXT("two nodes in the set"), seen->countSeen(), 2);

    const FS_DialogueSeenSaveRecord record = seen->getSnapshot();
    TestEqual(TEXT("the snapshot holds two NPCs"), record.entries.Num(), 2);
    TestTrue(TEXT("two snapshots of the same state are identical (sorted)"), seen->getSnapshot().entries[0].npcId == record.entries[0].npcId);

    UDialogueSaveParticipant* loaded = NewObject<UDialogueSaveParticipant>(GetTransientPackage());
    loaded->markSeen(FGuid::NewGuid(), TEXT("Old"));
    loaded->restore(record);
    TestTrue(TEXT("restore replaces the set"), loaded->hasSeen(npcA, TEXT("Hello")) && loaded->hasSeen(npcB, TEXT("Hello")) && loaded->countSeen() == 2);

    seen->clear();
    TestEqual(TEXT("clear empties it"), seen->countSeen(), 0);
    return true;
}

#endif
