// Doc B08 guide HV13.4: the automation specs of the Harvest & Corpse framework.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "EngineUtils.h"
#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestCharacter.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "HarvestCorpseFramework/HarvestSubsystem.h"
#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/HarvestSourceComponent.h"
#include "HarvestCorpseFramework/HarvestableCorpseActor.h"
#include "HarvestCorpseFramework/HarvestMath.h"
#include "HarvestCorpseFramework/DA_HarvestProfile.h"
#include "HarvestCorpseFramework/DA_TreeType.h"
#include "HarvestCorpseFramework/02Tags/T_HarvestCorpseFramework.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthSpotQuery.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthLineSink.h"
#include "HarvestCorpseFramework/Stubs/HarvestStubs.h"
#include "StructUtils/InstancedStruct.h"

namespace HarvestSpecHelpers{
    UDA_HarvestProfile* makeDeerProfile(const FGameplayTag& tag){
        UDA_HarvestProfile* profile = NewObject<UDA_HarvestProfile>(GetTransientPackage());
        profile->archetypeTag = tag;
        FS_HarvestYieldEntry meat;
        meat.itemId = TEXT("RawMeat");
        meat.quantity = 2;
        FS_HarvestYieldEntry hide;
        hide.itemId = TEXT("Hide");
        hide.quantity = 1;
        profile->yieldEntries = {meat, hide};
        profile->toolYieldMultiplier = 1.0f;
        profile->bareHandedYieldMultiplier = 0.5f;
        profile->despawnSeconds = 600.0f;
        profile->carrySlotCost = 2;
        return profile;
    }

    UDA_TreeType* makePineType(){
        UDA_TreeType* type = NewObject<UDA_TreeType>(GetTransientPackage());
        type->treeTypeId = TEXT("TestPine");
        type->growthStageMeshes.SetNum(2);   // 3 stages: two growth meshes and the standing tree
        type->regrowMinDays = 12;
        type->regrowMaxDays = 12;
        return type;
    }

    AActor* makeVictim(UWorld* world, const FGameplayTag& tag, FName weaponItemId = NAME_None){
        AActor* victim = world->SpawnActor<AActor>();
        UHarvestSourceComponent* source = NewObject<UHarvestSourceComponent>(victim);
        source->archetypeTag = tag;
        source->carriedWeaponItemId = weaponItemId;
        source->RegisterComponent();
        return victim;
    }

    int32 bagQuantity(AInventoryTestPlayerState* player, FName itemId){
        const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
        const UInventoryData* bag = inventory != nullptr ? inventory->getPersonalInventory() : nullptr;
        return bag != nullptr ? bag->getTotalQuantity(itemId) : -1;
    }
}

using namespace HarvestSpecHelpers;

BEGIN_DEFINE_SPEC(FHarvestSpec, "Awaken.Harvest", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
    TUniquePtr<FInventoryTestFixture> fixture;
    UHarvestSubsystem* harvest = nullptr;
    UHarvestServices* services = nullptr;
    FGameplayTag deerTag;
END_DEFINE_SPEC(FHarvestSpec)

void FHarvestSpec::Define(){
    BeforeEach([this](){
        FInventoryTestFixture::expectForeignStartupErrors(*this);
        fixture = MakeUnique<FInventoryTestFixture>();
        harvest = UHarvestSubsystem::get(fixture->world());
        services = UHarvestServices::get(fixture->world());
        deerTag = T_Harvest_Archetype_Animal_Deer;
        services->resetForTest();   // only what this test registers (the fixture has its own game instance)
        services->registerProfile(makeDeerProfile(deerTag));
        fixture->addStackable(TEXT("RawMeat"), 20);
        fixture->addStackable(TEXT("Hide"), 20);
        fixture->addStackable(TEXT("Cloth"), 20);
        fixture->addInstanced(TEXT("Spear"), 5, 100.0f);
    });
    AfterEach([this](){
        harvest = nullptr;
        services = nullptr;
        fixture.Reset();
    });

    Describe("Corpses", [this](){
        It("spawn from a death, by tag, and never for a player or without a profile", [this](){
            TestNotNull(TEXT("the world has the subsystem"), harvest);
            AActor* victim = makeVictim(fixture->world(), deerTag);
            AHarvestableCorpseActor* corpse = harvest->handleDeath(victim, nullptr);
            TestNotNull(TEXT("a deer gives a corpse (A87)"), corpse);
            TestEqual(TEXT("its archetype"), corpse != nullptr ? corpse->getArchetypeTag() : FGameplayTag(), deerTag);
            TestTrue(TEXT("the victim is hidden until it is destroyed next tick (HD4)"), victim->IsHidden());

            TestNull(TEXT("no source component, no corpse (HD3)"), harvest->handleDeath(fixture->world()->SpawnActor<AActor>(), nullptr));
            TestNull(TEXT("a tag with no profile, no corpse"), harvest->handleDeath(makeVictim(fixture->world(), T_Harvest_Archetype_Monster), nullptr));

            AInventoryTestPlayerState* player = fixture->makePlayer();
            AActor* playerBody = fixture->makeCharacterFor(player);
            UHarvestSourceComponent* source = NewObject<UHarvestSourceComponent>(playerBody);
            source->archetypeTag = deerTag;
            source->RegisterComponent();
            TestNull(TEXT("a dead player is never a corpse (A110)"), harvest->handleDeath(playerBody, nullptr));

            // HD6: a family profile serves its children.
            services->resetForTest();
            services->registerProfile(makeDeerProfile(T_Harvest_Archetype_Animal));
            TestNotNull(TEXT("Animal.Deer falls back to Animal"), services->findProfile(deerTag));
        });

        It("gives the deterministic yield, with a tool or bare-handed (3.2, A98)", [this](){
            AInventoryTestPlayerState* player = fixture->makePlayer();
            AActor* body = fixture->makeCharacterFor(player);

            AHarvestableCorpseActor* withTool = harvest->handleDeath(makeVictim(fixture->world(), deerTag), nullptr);
            withTool->setToolKindOverrideForTest(E_HarvestToolKind::Tool);
            const FS_HarvestCompletedMessage toolResult = withTool->completeHarvest(body);
            TestEqual(TEXT("tool: 2 meat"), bagQuantity(player, TEXT("RawMeat")), 2);
            TestEqual(TEXT("tool: 1 hide"), bagQuantity(player, TEXT("Hide")), 1);
            TestTrue(TEXT("the corpse is destroyed (3.2)"), !IsValid(withTool) || withTool->IsActorBeingDestroyed());
            TestEqual(TEXT("the message names the tool"), toolResult.toolKind, E_HarvestToolKind::Tool);

            AHarvestableCorpseActor* bare = harvest->handleDeath(makeVictim(fixture->world(), deerTag), nullptr);
            bare->setToolKindOverrideForTest(E_HarvestToolKind::BareHanded);
            bare->completeHarvest(body);
            TestEqual(TEXT("bare: +1 meat (2 x 0.5)"), bagQuantity(player, TEXT("RawMeat")), 3);
            TestEqual(TEXT("bare: +1 hide (minimum 1)"), bagQuantity(player, TEXT("Hide")), 2);
        });

        It("drops the surplus of a full bag and gives a Bandit's weapon whole (A89, HD9)", [this](){
            AInventoryTestPlayerState* player = fixture->makePlayer();
            AActor* body = fixture->makeCharacterFor(player);
            // RawMeat's limit is 20 (BeforeEach): fill the bag to 19, so one of the two meats fits.
            FS_ItemStack filler;
            filler.itemId = TEXT("RawMeat");
            filler.quantity = 19;
            UBFL_Inventory::grantOrDrop(player, filler);
            AHarvestableCorpseActor* corpse = harvest->handleDeath(makeVictim(fixture->world(), deerTag), nullptr);
            corpse->setToolKindOverrideForTest(E_HarvestToolKind::Tool);
            const FS_HarvestCompletedMessage result = corpse->completeHarvest(body);
            TestEqual(TEXT("the bag is full at 20"), bagQuantity(player, TEXT("RawMeat")), 20);
            TestTrue(TEXT("one meat stored (and the hide)"), result.quantityStored >= 1);
            TestEqual(TEXT("the other meat is dropped, never destroyed"), result.quantityDropped, 1);

            UDA_HarvestProfile* bandit = NewObject<UDA_HarvestProfile>(GetTransientPackage());
            bandit->archetypeTag = T_Harvest_Archetype_Human_Bandit;
            FS_HarvestYieldEntry cloth;
            cloth.itemId = TEXT("Cloth");
            bandit->yieldEntries = {cloth};
            bandit->includesCarriedWeapon = true;
            services->registerProfile(bandit);
            AHarvestableCorpseActor* banditCorpse = harvest->handleDeath(makeVictim(fixture->world(), T_Harvest_Archetype_Human_Bandit, TEXT("Spear")), nullptr);
            banditCorpse->setToolKindOverrideForTest(E_HarvestToolKind::BareHanded);
            const FS_HarvestCompletedMessage banditResult = banditCorpse->completeHarvest(body);
            TestEqual(TEXT("cloth + the weapon"), banditResult.itemsGranted.Num(), 2);
            TestEqual(TEXT("the weapon is quantity 1 even bare-handed"), banditResult.itemsGranted.IsValidIndex(1) ? banditResult.itemsGranted[1].quantity : -1, 1);
        });

        It("lets the first harvester win and pauses the lifetime only while a hold runs (A106 S3-F17, S3-F18)", [this](){
            AInventoryTestPlayerState* first = fixture->makePlayer();
            AActor* firstBody = fixture->makeCharacterFor(first);
            AActor* secondBody = fixture->makeCharacterFor(fixture->makePlayer());
            AHarvestableCorpseActor* corpse = harvest->handleDeath(makeVictim(fixture->world(), deerTag), nullptr);
            TestTrue(TEXT("the lifetime runs"), !corpse->isDespawnPaused() && corpse->getDespawnRemainingSeconds() > 0.0f);

            corpse->setToolKindOverrideForTest(E_HarvestToolKind::Tool);
            corpse->beginHarvestInteraction(firstBody);
            TestEqual(TEXT("harvesting"), corpse->getCorpseState(), E_CorpseState::Harvesting);
            TestTrue(TEXT("paused during the hold (3.4)"), corpse->isDespawnPaused());
            FGameplayTag reason;
            TestFalse(TEXT("a second harvester is refused"), IBPI_Interactable::Execute_canInteract(corpse, secondBody, reason));
            TestEqual(TEXT("… as in use"), reason, FGameplayTag(T_Interaction_FailReason_InUse));
            TestEqual(TEXT("a carry is refused mid-harvest (HD25)"), corpse->beginCarryCorpse(secondBody).failReason, FGameplayTag(T_Harvest_FailReason_BeingHarvested));

            corpse->endHarvestInteraction(firstBody);
            TestEqual(TEXT("lying again"), corpse->getCorpseState(), E_CorpseState::Lying);
            TestFalse(TEXT("the lifetime resumes"), corpse->isDespawnPaused());
            TestEqual(TEXT("no yield from a cancelled hold"), bagQuantity(first, TEXT("RawMeat")), 0);
        });

        It("is carried as a Heavy actor and is an ordinary corpse when dropped (3.2, A93)", [this](){
            AInventoryTestPlayerState* player = fixture->makePlayer();
            AActor* body = fixture->makeCharacterFor(player);
            AHarvestableCorpseActor* corpse = harvest->handleDeath(makeVictim(fixture->world(), deerTag), nullptr);
            const FS_CarryBeginResult begin = corpse->beginCarryCorpse(body);
            TestTrue(TEXT("accepted"), begin.succeeded());
            TestEqual(TEXT("carried"), corpse->getCorpseState(), E_CorpseState::Carried);
            TestTrue(TEXT("lifetime paused"), corpse->isDespawnPaused());
            FGameplayTag reason;
            TestFalse(TEXT("not harvestable while carried"), IBPI_Interactable::Execute_canInteract(corpse, body, reason));
            TestEqual(TEXT("… because it is carried"), reason, FGameplayTag(T_Harvest_FailReason_Carried));
            TestEqual(TEXT("not carryable twice"), IBPI_CarryableActor::Execute_getCarrySlotCost(corpse), 0);

            UCarryComponent* carry = UCarryComponent::findOn(body);
            const FS_CarryEndResult end = carry != nullptr ? carry->endCarry(begin.slotIndex, E_EndCarryReason::Dropped) : FS_CarryEndResult();
            TestTrue(TEXT("dropped"), end.succeeded());
            TestEqual(TEXT("lying where it was put down"), corpse->getCorpseState(), E_CorpseState::Lying);
            TestFalse(TEXT("its lifetime runs again"), corpse->isDespawnPaused());
        });
    });

    Describe("Trees", [this](){
        BeforeEach([this](){
            services->registerTreeType(makePineType());
            harvest->setRegrowSeedForTest(7);
        });

        It("regrows by stages, waits while the spot is blocked, removes ropes and stands again (3.5)", [this](){
            UStubTreeRegrowthSpotQuery* spot = Cast<UStubTreeRegrowthSpotQuery>(services->getRegrowthSpotQuery());
            UStubTreeRegrowthLineSink* sink = Cast<UStubTreeRegrowthLineSink>(services->getRegrowthLineSink());
            TestNotNull(TEXT("stub spot query registered"), spot);
            TestNotNull(TEXT("stub line sink registered"), sink);
            if(spot == nullptr || sink == nullptr){
                return;
            }
            spot->forcedAnswer = 0;
            const FGuid id = FHarvestMath::makeTreeId(TEXT("TestPine"), FVector(500.0f, 0.0f, 0.0f), 50.0f);
            // Cut at game time 0, day 0: day d is evaluated at d x 86400, so the counted days equal d.
            FS_TreeRecord& record = harvest->addCutRecord(id, TEXT("TestPine"), FVector(500.0f, 0.0f, 0.0f), 0.0f, 0, 0);
            TestEqual(TEXT("rolled once at the cut: 12 days (min = max)"), record.regrowDays, 12);

            harvest->evaluateTreesUpTo(3, 3 * FHarvestMath::gameSecondsPerDay);
            TestEqual(TEXT("day 3: a stump"), harvest->findTreeRecord(id)->stage, 0);
            harvest->evaluateTreesUpTo(4, 4 * FHarvestMath::gameSecondsPerDay);
            TestEqual(TEXT("day 4: stage 1"), harvest->findTreeRecord(id)->stage, 1);
            TestEqual(TEXT("the rope sink was asked once"), sink->callCount, 1);

            spot->forcedAnswer = 1;
            harvest->evaluateTreesUpTo(9, 9 * FHarvestMath::gameSecondsPerDay);
            TestEqual(TEXT("blocked: still stage 1"), harvest->findTreeRecord(id)->stage, 1);
            TestEqual(TEXT("blocked on days 8 and 9: two days postponed"), harvest->findTreeRecord(id)->postponedDays, 2);

            spot->forcedAnswer = 0;
            harvest->evaluateTreesUpTo(10, 10 * FHarvestMath::gameSecondsPerDay);
            TestEqual(TEXT("free again: stage 2 (counted day 8)"), harvest->findTreeRecord(id)->stage, 2);
            harvest->evaluateTreesUpTo(14, 14 * FHarvestMath::gameSecondsPerDay);
            TestNull(TEXT("day 14 (12 counted): standing, no record (3.6)"), harvest->findTreeRecord(id));
            TestEqual(TEXT("the sink was asked at every step"), sink->callCount, 3);
        });

        It("never regrows a tree whose root was removed (3.5)", [this](){
            const FGuid id = FHarvestMath::makeTreeId(TEXT("TestPine"), FVector(900.0f, 0.0f, 0.0f), 50.0f);
            harvest->addCutRecord(id, TEXT("TestPine"), FVector(900.0f, 0.0f, 0.0f), 0.0f, 0, 0);
            TestTrue(TEXT("removed"), harvest->removeRootById(id, nullptr));
            harvest->evaluateTreesUpTo(40, 40 * FHarvestMath::gameSecondsPerDay);
            const FS_TreeRecord* record = harvest->findTreeRecord(id);
            TestNotNull(TEXT("the record stays"), record);
            TestEqual(TEXT("RootRemoved"), record != nullptr ? record->state : E_TreeState::Standing, E_TreeState::RootRemoved);
            TestFalse(TEXT("a second removal does nothing"), harvest->removeRootById(id, nullptr));
        });

        It("keeps cut trees through a save and skips an unknown tree type (3.6, Doc R13 3.11)", [this](){
            const FGuid id = FHarvestMath::makeTreeId(TEXT("TestPine"), FVector(0.0f, 700.0f, 0.0f), 50.0f);
            FS_TreeRecord& record = harvest->addCutRecord(id, TEXT("TestPine"), FVector(0.0f, 700.0f, 0.0f), 30.0f, 123456, 3);
            record.stage = 1;
            record.postponedDays = 2;
            harvest->addCutRecord(FGuid::NewGuid(), TEXT("NoSuchTree"), FVector::ZeroVector, 0.0f, 0, 0);

            FInstancedStruct snapshot;
            TestTrue(TEXT("a snapshot"), IBPI_SaveParticipant::Execute_getSnapshotForSave(harvest, snapshot));
            TestEqual(TEXT("key"), IBPI_SaveParticipant::Execute_getSaveKey(harvest), FName(TEXT("Harvest.Trees")));
            TestTrue(TEXT("restored"), IBPI_SaveParticipant::Execute_restoreFromSnapshot(harvest, snapshot, 1));

            const FS_TreeRecord* restored = harvest->findTreeRecord(id);
            TestNotNull(TEXT("the pine is back"), restored);
            if(restored != nullptr){
                TestEqual(TEXT("cut time kept (A93 EX6)"), restored->cutGameTime, static_cast<int64>(123456));
                TestEqual(TEXT("cut day kept"), restored->cutDay, static_cast<int64>(3));
                TestEqual(TEXT("regrow days kept, not re-rolled (S3-F20)"), restored->regrowDays, 12);
                TestEqual(TEXT("stage kept"), restored->stage, 1);
                TestEqual(TEXT("postponed kept"), restored->postponedDays, 2);
            }
            TestEqual(TEXT("the unknown type was skipped"), harvest->getTreeRecords().Num(), 1);
        });
    });
}

#endif
