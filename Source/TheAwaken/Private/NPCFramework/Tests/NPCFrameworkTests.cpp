// Private/NPCFramework/Tests/NPCFrameworkTests.cpp
// Doc R16 guide section 8.4: the automation spec of the NPC framework (tiers 1 and 2 of Doc B22 3.7). Test 7 (listen server + client) is the
// manual two-player check of 8.5.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestCharacter.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UInventorySettings.h"
#include "NPCFramework/NPC_Base.h"
#include "NPCFramework/NPCAmbientVoiceComponent.h"
#include "NPCFramework/NPCBarkSubsystem.h"
#include "NPCFramework/UNPCSettings.h"
#include "NPCFramework/02Tags/T_NPCFramework.h"
#include "AINPCFramework/DA_DutyDefinition.h"
#include "AINPCFramework/DA_FactionDefinition.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "AINPCFramework/FactionRelationshipSubsystem.h"
#include "AINPCFramework/GoalComponent.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "CinematicFramework/01Structs/S_CinematicFramework.h"
#include "CinematicFramework/02Tags/T_CinematicFramework.h"
#include "CombatFramework/CombatComponent.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "DialogueFramework/DA_DialogueTree.h"
#include "DialogueFramework/DialogueComponent.h"
#include "GameFrameworkClassTable/AwakenPlayerState.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagsManager.h"

namespace NPCSpecHelpers{
    FGameplayTag tag(const TCHAR* name){
        return UGameplayTagsManager::Get().RequestGameplayTag(FName(name), false);
    }

    UDA_FactionDefinition* makeFaction(const FGameplayTag& factionTag, const FGameplayTag& other, E_FactionRelationship relation){
        UDA_FactionDefinition* faction = NewObject<UDA_FactionDefinition>(GetTransientPackage());
        faction->factionTag = factionTag;
        FS_FactionRelation row;
        row.otherFactionTag = other;
        row.relation = relation;
        faction->relations.Add(row);
        return faction;
    }

    void registerFactions(UWorld* world){
        UFactionRelationshipSubsystem* factions = UFactionRelationshipSubsystem::get(world);
        factions->resetForTest();
        factions->registerFaction(makeFaction(T_Faction_Player, tag(TEXT("Faction.Survivor")), E_FactionRelationship::Friendly));
        factions->registerFaction(makeFaction(tag(TEXT("Faction.Survivor")), T_Faction_Player, E_FactionRelationship::Friendly));
    }

    UDA_NPCProfile* makeProfile(){
        UDA_NPCProfile* profile = NewObject<UDA_NPCProfile>(GetTransientPackage());
        profile->factionTag = tag(TEXT("Faction.Survivor"));
        profile->maxHP = 100.0f;
        UDA_DutyDefinition* gather = NewObject<UDA_DutyDefinition>(GetTransientPackage());
        gather->dutyTag = T_AI_Duty_GatherWood;
        UDA_DutyDefinition* standby = NewObject<UDA_DutyDefinition>(GetTransientPackage());
        standby->dutyTag = T_AI_Duty_Standby;
        profile->duties = {gather, standby};
        profile->defaultDuty = T_AI_Duty_GatherWood;
        profile->ambientVoiceTag = T_AI_State_Fleeing;   // any valid tag: no audio plays in a spec
        profile->barkEligibilityRadius = 1500.0f;
        return profile;
    }

    // Entry "a" leads on to "b": the conversation stays open after the entry node.
    UDA_DialogueTree* makeTree(E_DialogueWho who){
        UDA_DialogueTree* tree = NewObject<UDA_DialogueTree>(GetTransientPackage());
        tree->treeId = TEXT("NPCSpecTree");
        tree->whoCanTalk = who;
        tree->entryNodeId = TEXT("a");
        FS_DialogueNode first;
        first.nodeId = TEXT("a");
        first.textKey = TEXT("NPC.Test.A");
        first.nextNodeId = TEXT("b");
        FS_DialogueNode last;
        last.nodeId = TEXT("b");
        last.textKey = TEXT("NPC.Test.B");
        tree->nodes = {first, last};
        return tree;
    }

    // R14's order: SpawnActorDeferred, the class data, prepareSpawn, FinishSpawning, initializeFromSpawn.
    ANPC_Base* spawnNpc(UWorld* world, UDA_NPCProfile* profile, UDA_DialogueTree* tree, const FVector& location){
        const FTransform transform(FRotator::ZeroRotator, location);
        ANPC_Base* npc = world->SpawnActorDeferred<ANPC_Base>(ANPC_Base::StaticClass(), transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        npc->dialogueTree = tree;
        npc->displayNameKey = TEXT("NPC.Name.Test");
        FS_NPCSpawnContext context;
        context.npcId = FGuid::NewGuid();
        npc->prepareSpawn(profile, context);
        npc->FinishSpawning(transform);
        npc->initializeFromSpawn(context);
        return npc;
    }

    // A player the dialogue component accepts: a controller with UDialogueComponent, AAwakenPlayerState (it has the ASC) and a pawn.
    APlayerController* makeTalker(UWorld* world, const FVector& location){
        APlayerController* controller = world->SpawnActor<APlayerController>();
        UDialogueComponent* dialogue = NewObject<UDialogueComponent>(controller, TEXT("Dialogue"));
        dialogue->RegisterComponent();
        AAwakenPlayerState* state = world->SpawnActor<AAwakenPlayerState>();
        state->SetOwner(controller);
        controller->PlayerState = state;
        AInventoryTestCharacter* pawn = world->SpawnActor<AInventoryTestCharacter>(location, FRotator::ZeroRotator);
        controller->Possess(pawn);
        pawn->SetPlayerState(state);
        return controller;
    }

    void raiseScene(UWorld* world, const FGameplayTag& channel, const FGameplayTag& sceneTag, APlayerState* player, AActor* listed){
        FS_CinematicSceneMessage message;
        message.sceneTag = sceneTag;
        message.player = player;
        if(listed != nullptr){
            message.actors.Add(listed);
        }
        UGameplayMessageSubsystem::Get(world).BroadcastMessage(channel, message);
    }
}

using namespace NPCSpecHelpers;

BEGIN_DEFINE_SPEC(FNPCSpec, "Awaken.NPC", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
    TUniquePtr<FInventoryTestFixture> fixture;
    UWorld* world = nullptr;
END_DEFINE_SPEC(FNPCSpec)

void FNPCSpec::Define(){
    BeforeEach([this](){
        FInventoryTestFixture::expectForeignStartupErrors(*this);
        fixture = MakeUnique<FInventoryTestFixture>();
        world = fixture->world();
        registerFactions(world);
        UDA_ItemDefinition* unarmed = fixture->addInstanced(UInventorySettings::get()->unarmedItemId, 1, 0.0f);
        unarmed->weaponType = E_WeaponType::Melee;
        UNPCBarkSubsystem::get(world)->resetForTest();
        ANPC_Base::setQuestsEnabledOverrideForTest(TOptional<bool>());
    });
    AfterEach([this](){
        ANPC_Base::setQuestsEnabledOverrideForTest(TOptional<bool>());
        world = nullptr;
        fixture.Reset();
    });

    It("1. gates a bark within 2 s and 20 m, and limits the barks still playing in an area", [this](){
        UNPCBarkSubsystem* gate = UNPCBarkSubsystem::get(world);
        const FVector here(0, 0, 0);
        FGameplayTag reason;
        gate->addRecordForTest(here, 10.0, false);
        gate->setNowOverrideForTest(11.9);
        TestFalse(TEXT("1.9 s after a near bark: gated"), gate->canBark(FVector(500, 0, 0), reason));
        TestEqual(TEXT("the reason is AmbientVoiceGated"), reason, T_NPC_FailReason_AmbientVoiceGated.GetTag());
        TestTrue(TEXT("a far NPC is never gated"), gate->canBark(FVector(UNPCSettings::get()->gateRadiusCm + 100.0f, 0, 0), reason));
        gate->setNowOverrideForTest(12.0);
        TestTrue(TEXT("2.0 s after: allowed (the window is open at its end)"), gate->canBark(FVector(500, 0, 0), reason));

        gate->resetForTest();
        gate->setNowOverrideForTest(100.0);
        gate->addRecordForTest(here, 50.0, true);
        gate->addRecordForTest(FVector(300, 0, 0), 60.0, true);
        reason = FGameplayTag();
        TestFalse(TEXT("two barks still playing in the area: the third is refused"), gate->canBark(FVector(100, 0, 0), reason));
        TestEqual(TEXT("the reason is AreaLimitReached"), reason, T_NPC_FailReason_AreaLimitReached.GetTag());
        TestTrue(TEXT("outside the area radius: allowed"), gate->canBark(FVector(gate->getAreaRadius() + 500.0f, 0, 0), reason));
        gate->resetForTest();
        gate->setNowOverrideForTest(100.0);
        gate->addRecordForTest(here, 50.0, true);
        gate->addRecordForTest(FVector(300, 0, 0), 60.0, false);
        TestTrue(TEXT("one still playing: allowed"), gate->canBark(FVector(100, 0, 0), reason));
    });

    It("2. answers Talk with Interaction.Talk, keeps one talker, refuses Busy while a scene holds it, and offers no Talk without a tree", [this](){
        AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);
        ANPC_Base* npc = spawnNpc(world, makeProfile(), makeTree(E_DialogueWho::Anyone), FVector(0, 0, 100));
        ANPC_Base* mute = spawnNpc(world, makeProfile(), nullptr, FVector(800, 0, 100));
        AInventoryTestPlayerState* first = fixture->makePlayer();
        AInventoryTestPlayerState* second = fixture->makePlayer();
        AInventoryTestCharacter* firstPawn = fixture->makeCharacterFor(first);
        TestEqual(TEXT("the interaction tag is B11's Interaction.Talk"), IBPI_Interactable::Execute_getInteractionTag(npc), T_Interaction_Talk.GetTag());
        TestEqual(TEXT("a press"), IBPI_Interactable::Execute_getInteractionKind(npc), E_InteractionKind::Press);
        TestEqual(TEXT("no B18 lock: the dialogue lock is its own"), IBPI_Interactable::Execute_getLockPolicy(npc), E_InteractionLockPolicy::None);
        TestEqual(TEXT("the prompt verb key"), IBPI_Interactable::Execute_getPrompt(npc, firstPawn).verbText, UNPCSettings::get()->talkPromptVerbKey);
        TestEqual(TEXT("the prompt name key"), IBPI_Interactable::Execute_getPrompt(npc, firstPawn).objectName, FName(TEXT("NPC.Name.Test")));
        TestTrue(TEXT("with a tree and alive: Talk is offered"), IBPI_Interactable::Execute_isInteractableBy(npc, firstPawn));
        TestFalse(TEXT("no tree: no Talk option (3.4)"), IBPI_Interactable::Execute_isInteractableBy(mute, firstPawn));
        TestEqual(TEXT("NPCId is B12's npcId (problem 3)"), IBPI_DialogueNpc::Execute_getNpcId(npc), npc->npcId);

        TestTrue(TEXT("the first player takes the lock"), IBPI_DialogueNpc::Execute_tryTakeTalkLock(npc, first));
        TestTrue(TEXT("talkingPawn is the first player's pawn (replicated for barks and facing)"), npc->getTalkingPawn() == firstPawn);
        TestTrue(TEXT("the look target is the talker (faceTalker)"), IBPI_LookTargetSource::Execute_getLookTarget(npc) == firstPawn);
        TestFalse(TEXT("a second player is refused while the first talks (Busy)"), IBPI_DialogueNpc::Execute_tryTakeTalkLock(npc, second));
        IBPI_DialogueNpc::Execute_releaseTalkLock(npc, second);
        TestTrue(TEXT("only the holder releases it"), IBPI_DialogueNpc::Execute_getTalkingPlayer(npc) == first);
        IBPI_DialogueNpc::Execute_releaseTalkLock(npc, first);
        TestNull(TEXT("released"), IBPI_DialogueNpc::Execute_getTalkingPlayer(npc));
        TestNull(TEXT("talkingPawn cleared"), npc->getTalkingPawn());

        npc->takeByScene(tag(TEXT("Cinematic")), first);
        FGameplayTag reason;
        TestFalse(TEXT("held by a scene: Talk refused"), IBPI_Interactable::Execute_canInteract(npc, firstPawn, reason));
        TestEqual(TEXT("with Busy, before R11 is asked (problem 7)"), reason, T_Interaction_FailReason_Busy.GetTag());
        TestFalse(TEXT("a scripted start cannot take a held NPC either"), IBPI_DialogueNpc::Execute_tryTakeTalkLock(npc, second));
        npc->releaseByScene(tag(TEXT("Cinematic")), first);
        TestFalse(TEXT("free again, but no dialogue component on this test controller: NotAllowedInState"), IBPI_Interactable::Execute_canInteract(npc, firstPawn, reason));
        TestEqual(TEXT("NotAllowedInState"), reason, T_Interaction_FailReason_NotAllowedInState.GetTag());
    });

    It("3. hands the NPC to scenes by count and gives the same duty back after the last release", [this](){
        AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);
        ANPC_Base* npc = spawnNpc(world, makeProfile(), makeTree(E_DialogueWho::Anyone), FVector(0, 0, 100));
        AInventoryTestPlayerState* first = fixture->makePlayer();
        AInventoryTestPlayerState* second = fixture->makePlayer();
        UGoalComponent* goal = npc->getGoal();
        const FGameplayTag sceneA = tag(TEXT("Cinematic"));
        const FGameplayTag sceneB = T_Cinematic_SceneStarted;   // any second tag stands for a second scene
        goal->setDuty(T_AI_Duty_Standby);
        const FGameplayTag dutyBefore = goal->getCurrentDuty();

        raiseScene(world, T_Cinematic_SceneStarted, sceneA, first, npc);
        TestEqual(TEXT("SceneStarted listing the NPC: one record"), npc->getSceneControlCount(), 1);
        TestTrue(TEXT("B12 marks it Suspended (replicated: clients refuse Talk and stop barks)"), npc->hasStateTag(T_AI_State_Suspended));
        raiseScene(world, T_Cinematic_SceneStarted, sceneA, second, nullptr);
        TestEqual(TEXT("a scene that does not list it changes nothing"), npc->getSceneControlCount(), 1);
        raiseScene(world, T_Cinematic_SceneStarted, sceneB, second, npc);
        TestEqual(TEXT("a second scene for another player: two records"), npc->getSceneControlCount(), 2);

        raiseScene(world, T_Cinematic_SceneEnded, sceneA, first, nullptr);
        TestEqual(TEXT("SceneEnded with an empty actor list still releases its record"), npc->getSceneControlCount(), 1);
        TestTrue(TEXT("still held by the second scene"), npc->hasStateTag(T_AI_State_Suspended));
        raiseScene(world, T_Cinematic_SceneEnded, sceneB, first, nullptr);
        TestEqual(TEXT("an end for a scene/player pair that does not hold it is ignored"), npc->getSceneControlCount(), 1);
        raiseScene(world, T_Cinematic_SceneEnded, sceneB, second, nullptr);
        TestEqual(TEXT("the last release frees it"), npc->getSceneControlCount(), 0);
        TestFalse(TEXT("not Suspended (B12's listener did not count twice: problem 30)"), npc->hasStateTag(T_AI_State_Suspended));
        TestEqual(TEXT("the same duty is back (R16 3.6)"), goal->getCurrentDuty(), dutyBefore);
    });

    It("4. ends a real R11 conversation with NPCDied when the NPC dies, and releases the player at once", [this](){
        AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);
        ANPC_Base* npc = spawnNpc(world, makeProfile(), makeTree(E_DialogueWho::Anyone), FVector(0, 0, 100));
        APlayerController* talker = makeTalker(world, FVector(150, 0, 100));
        APlayerController* other = makeTalker(world, FVector(-150, 0, 100));
        IBPI_Interactable::Execute_interact(npc, talker->GetPawn());
        TestTrue(TEXT("Talk started an R11 conversation"), UDialogueComponent::isPlayerTalking(talker->PlayerState));
        TestTrue(TEXT("the NPC holds the talker's lock"), IBPI_DialogueNpc::Execute_getTalkingPlayer(npc) == talker->PlayerState);
        TestTrue(TEXT("talkingPawn is the talker's pawn"), npc->getTalkingPawn() == talker->GetPawn());
        FGameplayTag reason;
        TestFalse(TEXT("a second player is refused"), IBPI_Interactable::Execute_canInteract(npc, other->GetPawn(), reason));
        TestEqual(TEXT("with Busy"), reason, T_Interaction_FailReason_Busy.GetTag());

        npc->getCombat()->confirmDeath(npc, nullptr, T_DamageType_Melee.GetTag());
        TestFalse(TEXT("the conversation ended with the NPC's death"), UDialogueComponent::isPlayerTalking(talker->PlayerState));
        TestNull(TEXT("the lock is free"), IBPI_DialogueNpc::Execute_getTalkingPlayer(npc));
        TestNull(TEXT("talkingPawn cleared"), npc->getTalkingPawn());
        TestFalse(TEXT("the bark timer is cleared (Step 8 item 6)"), npc->getAmbientVoice()->isRunning());
        TestFalse(TEXT("dead: isNpcAlive is false (problem 11)"), IBPI_DialogueNpc::Execute_isNpcAlive(npc));
    });

    It("4b. a scene that takes the NPC ends its open conversation (SceneTookNPC)", [this](){
        AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);
        ANPC_Base* npc = spawnNpc(world, makeProfile(), makeTree(E_DialogueWho::Anyone), FVector(0, 0, 100));
        APlayerController* talker = makeTalker(world, FVector(150, 0, 100));
        IBPI_Interactable::Execute_interact(npc, talker->GetPawn());
        TestTrue(TEXT("talking"), UDialogueComponent::isPlayerTalking(talker->PlayerState));
        raiseScene(world, T_Cinematic_SceneStarted, tag(TEXT("Cinematic")), talker->PlayerState, npc);
        TestFalse(TEXT("the scene ended the conversation"), UDialogueComponent::isPlayerTalking(talker->PlayerState));
        TestNull(TEXT("the lock is free"), IBPI_DialogueNpc::Execute_getTalkingPlayer(npc));
        TestEqual(TEXT("the scene holds the NPC"), npc->getSceneControlCount(), 1);
    });

    It("5. lets no bark attempt pass while talking, in a scene, fleeing, hidden or out of radius", [this](){
        AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);
        ANPC_Base* npc = spawnNpc(world, makeProfile(), makeTree(E_DialogueWho::Anyone), FVector(0, 0, 100));
        AInventoryTestPlayerState* player = fixture->makePlayer();
        AInventoryTestCharacter* listener = fixture->makeCharacterFor(player);
        listener->SetActorLocation(FVector(1000, 0, 100));
        UNPCBarkSubsystem* gate = UNPCBarkSubsystem::get(world);
        gate->setListenerPawnOverrideForTest(listener);
        const UNPCAmbientVoiceComponent* voice = npc->getAmbientVoice();
        const UDA_NPCProfile& profile = *npc->getProfile();
        FGameplayTag reason;
        TestTrue(TEXT("idle, a player within 15 m: eligible"), voice->isEligible(*npc, profile, reason));

        IBPI_DialogueNpc::Execute_tryTakeTalkLock(npc, player);
        TestFalse(TEXT("talking: not eligible"), voice->isEligible(*npc, profile, reason));
        TestEqual(TEXT("NotEligibleToSpeak"), reason, T_NPC_FailReason_NotEligibleToSpeak.GetTag());
        IBPI_DialogueNpc::Execute_releaseTalkLock(npc, player);

        npc->takeByScene(tag(TEXT("Cinematic")), player);
        TestFalse(TEXT("in a scene: not eligible"), voice->isEligible(*npc, profile, reason));
        npc->releaseByScene(tag(TEXT("Cinematic")), player);

        npc->setStateTag(T_AI_State_Fleeing, true);
        TestFalse(TEXT("fleeing: not eligible"), voice->isEligible(*npc, profile, reason));
        npc->setStateTag(T_AI_State_Fleeing, false);

        npc->setPhaseHidden(true);
        TestFalse(TEXT("hidden outside its activity window: not eligible"), voice->isEligible(*npc, profile, reason));
        npc->setPhaseHidden(false);

        listener->SetActorLocation(FVector(1501, 0, 100));
        TestFalse(TEXT("the player 1 cm beyond the radius: not eligible"), voice->isEligible(*npc, profile, reason));
        listener->SetActorLocation(FVector(1500, 0, 100));
        TestTrue(TEXT("exactly at the radius: eligible (inclusive)"), voice->isEligible(*npc, profile, reason));
    });

    It("6. removes a story-only NPC when quests are off, and keeps a helper NPC beside it", [this](){
        AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);
        ANPC_Base::setQuestsEnabledOverrideForTest(false);
        ANPC_Base* story = spawnNpc(world, makeProfile(), makeTree(E_DialogueWho::HostOnly), FVector(0, 0, 100));
        ANPC_Base* helper = spawnNpc(world, makeProfile(), makeTree(E_DialogueWho::Anyone), FVector(500, 0, 100));
        TestTrue(TEXT("the story-only NPC no longer exists"), !IsValid(story) || story->IsActorBeingDestroyed());
        TestTrue(TEXT("the helper NPC exists"), IsValid(helper) && !helper->IsActorBeingDestroyed() && helper->isAIInitialized());
        ANPC_Base::setQuestsEnabledOverrideForTest(true);
        ANPC_Base* storyWithQuests = spawnNpc(world, makeProfile(), makeTree(E_DialogueWho::HostOnly), FVector(1000, 0, 100));
        TestTrue(TEXT("with quests on, the story-only NPC exists"), IsValid(storyWithQuests) && !storyWithQuests->IsActorBeingDestroyed());
    });

    It("8. a copy spawned from the NPC's class keeps its tree and name (class defaults, problem 28)", [this](){
        // The per-NPC Blueprints of section 6 (BP_NPC_<Name>): their class defaults are what R14 spawns.
        UClass* helperClass = LoadClass<ANPC_Base>(nullptr, TEXT("/Game/Awaken/NPC/BP_NPC_Test.BP_NPC_Test_C"));
        UClass* storyClass = LoadClass<ANPC_Base>(nullptr, TEXT("/Game/Awaken/NPC/BP_NPC_TestStory.BP_NPC_TestStory_C"));
        if(helperClass == nullptr || storyClass == nullptr){
            AddError(TEXT("BP_NPC_Test or BP_NPC_TestStory is missing (run the R16 content script)"));
            return;
        }
        AddExpectedError(TEXT("has no behaviorStateTree"), EAutomationExpectedErrorFlags::Contains, 0);
        const ANPC_Base* defaults = GetDefault<ANPC_Base>(helperClass);
        const FTransform transform(FRotator::ZeroRotator, FVector(0, 0, 100));
        ANPC_Base* copy = world->SpawnActorDeferred<ANPC_Base>(helperClass, transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        FS_NPCSpawnContext context;
        context.npcId = FGuid::NewGuid();
        copy->prepareSpawn(makeProfile(), context);
        copy->FinishSpawning(transform);
        copy->initializeFromSpawn(context);
        TestFalse(TEXT("the Blueprint has a tree"), defaults->dialogueTree.IsNull());
        TestEqual(TEXT("the spawned copy has the class's tree"), copy->dialogueTree.ToSoftObjectPath(), defaults->dialogueTree.ToSoftObjectPath());
        TestEqual(TEXT("and its name key"), copy->displayNameKey, FName(TEXT("NPC.Name.Test")));
        TestTrue(TEXT("and can be talked to"), IBPI_Interactable::Execute_isInteractableBy(copy, nullptr));
        ANPC_Base::setQuestsEnabledOverrideForTest(false);
        TestFalse(TEXT("R14's Peaceful start asks the class: a HostOnly default tree is not placed"), ANPC_Base::shouldClassExist(world, storyClass));
        TestTrue(TEXT("a helper NPC's class is placed"), ANPC_Base::shouldClassExist(world, helperClass));
        ANPC_Base::setQuestsEnabledOverrideForTest(true);
        TestTrue(TEXT("with quests on the story NPC is placed"), ANPC_Base::shouldClassExist(world, storyClass));
    });
}

#endif
