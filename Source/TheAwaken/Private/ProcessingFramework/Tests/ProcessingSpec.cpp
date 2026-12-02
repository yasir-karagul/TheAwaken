// Doc B10 guide PR15.5: the automation spec of the Processing framework.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingFramework/BuildingSubsystem.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "ItemInventoryFramework/Stubs/InventoryStubs.h"
#include "ItemInventoryFramework/03Interfaces/BPI_LooseItemSpawner.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "SaveFramework/03Interfaces/BPI_SaveParticipant.h"
#include "ProcessingFramework/DA_ProcessingRecipe.h"
#include "ProcessingFramework/ProcessingComponent.h"
#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"
#include "ProcessingFramework/Tests/ProcessingTestWorld.h"

// Unique names: TransportSpec and CarrySpec share this module's unity build (the B09 review finding).
namespace ProcessingSpecHelpers{
    FS_ItemRef processingRef(FName itemId, const FGuid& instanceId = FGuid()){
        FS_ItemRef ref;
        ref.itemId = itemId;
        ref.instanceId = instanceId;
        return ref;
    }

    FS_ProcessingCheckOptions processingSkipChecks(){
        FS_ProcessingCheckOptions options;
        options.skipPlayerChecks = true;
        return options;
    }

    // The reason of the last Processing.JobInterrupted on this world.
    struct FProcessingInterruptWatch{
        FGameplayMessageListenerHandle handle;
        int32 count = 0;
        FGameplayTag reason;

        explicit FProcessingInterruptWatch(UWorld* world){
            handle = UGameplayMessageSubsystem::Get(world).RegisterListener<FS_ProcessingJobMessage>(T_Processing_JobInterrupted.GetTag(), [this](FGameplayTag channel, const FS_ProcessingJobMessage& message){
                count++;
                reason = message.reasonTag;
            });
        }

        ~FProcessingInterruptWatch(){
            handle.Unregister();
        }
    };
}

using namespace ProcessingSpecHelpers;

BEGIN_DEFINE_SPEC(FProcessingSpec, "Awaken.Processing", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FProcessingSpec)

void FProcessingSpec::Define(){
    BeforeEach([this](){
        FInventoryTestFixture::expectForeignStartupErrors(*this);
    });

    Describe("Data and save", [this](){
        It("finds a recipe only at its station, is the World participant, and restores a running job", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addStackable(TEXT("RawMeat"), 50);
            test.build.fixture.addStackable(TEXT("DriedMeat"), 50);
            test.addProcessingRecipe(TEXT("DryMeat"), TEXT("RawMeat"), TEXT("DriedMeat"), 1, 1000, T_Station_DryingRack);
            TestNotNull(TEXT("at a rack"), test.processing->findRecipe(TEXT("RawMeat"), FGameplayTagContainer(T_Station_DryingRack.GetTag()), false));
            TestNull(TEXT("not at a fire"), test.processing->findRecipe(TEXT("RawMeat"), FGameplayTagContainer(T_Station_HeatSource.GetTag()), false));
            TestTrue(TEXT("a World save participant (R13 3.4)"), test.processing->GetClass()->ImplementsInterface(UBPI_SaveParticipant::StaticClass())
                && IBPI_SaveParticipant::Execute_getSaveKey(test.processing) == FName(TEXT("Processing.World")));
            UProcessingComponent* rack = test.makeStation(T_Station_DryingRack);
            test.bag()->addStack(TEXT("RawMeat"), 2);
            test.processing->insertFromBag(test.player, rack, processingRef(TEXT("RawMeat")), 0, processingSkipChecks());
            test.setClock(test.clock + 400);
            FInstancedStruct snapshot;
            IBPI_SaveParticipant::Execute_getSnapshotForSave(test.processing, snapshot);
            IBPI_SaveParticipant::Execute_restoreFromSnapshot(test.processing, snapshot, UProcessingSubsystem::currentSnapshotVersion);
            const FS_ProcessingStationRecord* restored = test.processing->findStation(rack->getStationId());
            TestTrue(TEXT("the same job after a restore"), restored != nullptr && restored->job.recipeId == FName(TEXT("DryMeat")) && restored->job.remainingInputCount == 1);
            test.setClock(test.clock + 600);
            TestEqual(TEXT("and it finishes on time"), test.processing->findStation(rack->getStationId())->job.completedUnits, 1);
        });
    });

    Describe("Timed job", [this](){
        It("takes one unit, is ready exactly at its duration, and is collected once", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addStackable(TEXT("RawMeat"), 50);
            test.build.fixture.addStackable(TEXT("DriedMeat"), 50);
            test.addProcessingRecipe(TEXT("DryMeat"), TEXT("RawMeat"), TEXT("DriedMeat"), 1, 1000, T_Station_DryingRack);
            UProcessingComponent* rack = test.makeStation(T_Station_DryingRack);
            test.bag()->addStack(TEXT("RawMeat"), 2);
            const FS_ProcessingResult inserted = test.processing->insertFromBag(test.player, rack, processingRef(TEXT("RawMeat")), 0, processingSkipChecks());
            TestTrue(TEXT("started with one unit (single-shot)"), inserted.succeeded() && inserted.quantity == 1);
            TestEqual(TEXT("one meat left in the bag"), test.bag()->getTotalQuantity(TEXT("RawMeat")), 1);
            TestTrue(TEXT("InProgress"), rack->getJobView().stateTag == T_Processing_State_InProgress);
            test.setClock(test.clock + 999);
            TestEqual(TEXT("not at 999 s"), rack->getJobView().completedUnits, 0);
            test.setClock(test.clock + 1);
            TestTrue(TEXT("Ready at 1000 s"), rack->getJobView().stateTag == T_Processing_State_Ready);
            TestTrue(TEXT("collected"), test.processing->collectJob(test.player, rack, processingSkipChecks()).succeeded());
            TestEqual(TEXT("one dried meat"), test.bag()->getTotalQuantity(TEXT("DriedMeat")), 1);
            TestNull(TEXT("the station is clear"), test.processing->findStation(rack->getStationId()));
            TestTrue(TEXT("a second collect finds nothing (PD15)"), test.processing->collectJob(test.player, rack, processingSkipChecks()).failReason == T_Processing_FailReason_NothingToCollect);
        });
    });

    Describe("Mid-job insert", [this](){
        It("refuses a second item without touching the job, and an item no recipe takes", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addStackable(TEXT("RawMeat"), 50);
            test.build.fixture.addStackable(TEXT("DriedMeat"), 50);
            test.build.fixture.addStackable(TEXT("Seed_Carrot"), 50);
            test.addProcessingRecipe(TEXT("DryMeat"), TEXT("RawMeat"), TEXT("DriedMeat"), 1, 1000, T_Station_DryingRack);
            UProcessingComponent* rack = test.makeStation(T_Station_DryingRack);
            test.bag()->addStack(TEXT("RawMeat"), 2);
            test.bag()->addStack(TEXT("Seed_Carrot"), 1);
            test.processing->insertFromBag(test.player, rack, processingRef(TEXT("RawMeat")), 0, processingSkipChecks());
            test.setClock(test.clock + 300);
            TestTrue(TEXT("mid-job: refused InUse (round 4)"), test.processing->insertFromBag(test.player, rack, processingRef(TEXT("RawMeat")), 0, processingSkipChecks()).failReason == T_Interaction_FailReason_InUse);
            const FS_ProcessingStationRecord* busy = test.processing->findStation(rack->getStationId());
            TestTrue(TEXT("the job is not reset: 300 s kept, one unit"), busy != nullptr && busy->job.progressSoFar == 300 && busy->job.remainingInputCount == 1);
            TestEqual(TEXT("nothing left the bag"), test.bag()->getTotalQuantity(TEXT("RawMeat")), 1);
            TestTrue(TEXT("a seed on a rack: NoRecipe"), test.processing->insertFromBag(test.player, rack, processingRef(TEXT("Seed_Carrot")), 0, processingSkipChecks()).failReason == T_Processing_FailReason_NoRecipe);
        });
    });

    Describe("Heat gate", [this](){
        It("needs a lit fire to start, pauses with its progress when it goes out, and resumes when relit", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addStackable(TEXT("RawFish"), 50);
            test.build.fixture.addStackable(TEXT("CookedFish"), 50);
            test.addProcessingRecipe(TEXT("CookFish"), TEXT("RawFish"), TEXT("CookedFish"), 1, 300, T_Station_HeatSource);
            FGuid fireId;
            UProcessingComponent* fire = test.makeCampfire(fireId);
            test.bag()->addStack(TEXT("RawFish"), 2);
            FS_BuildCheckOptions buildOptions;
            buildOptions.skipPlayerChecks = true;
            buildOptions.skipCost = true;
            test.build.building->setLightLit(test.player, fireId, false, buildOptions);
            TestTrue(TEXT("unlit: RequirementNotMet (PD13)"), test.processing->insertFromBag(test.player, fire, processingRef(TEXT("RawFish")), 0, processingSkipChecks()).failReason == T_Processing_FailReason_RequirementNotMet);
            test.build.building->setLightLit(test.player, fireId, true, buildOptions);
            TestTrue(TEXT("lit: started"), test.processing->insertFromBag(test.player, fire, processingRef(TEXT("RawFish")), 0, processingSkipChecks()).succeeded());
            FProcessingInterruptWatch watch(test.build.fixture.world());
            test.build.building->testGameTime = test.clock + 100;
            test.build.building->setLightLit(test.player, fireId, false, buildOptions);   // put out at 100 s
            const FS_ProcessingStationRecord* paused = test.processing->findStation(fireId);
            TestTrue(TEXT("paused with 100 s kept (3.3)"), paused != nullptr && paused->job.isPaused && paused->job.progressSoFar == 100);
            TestTrue(TEXT("JobInterrupted: HeatLost"), watch.count == 1 && watch.reason == T_Processing_Reason_HeatLost);
            test.setClock(test.clock + 1000);
            test.build.building->setLightLit(test.player, fireId, true, buildOptions);    // relit 900 s later
            test.setClock(test.clock + 199);
            TestEqual(TEXT("not yet 199 s after the relight"), fire->getJobView().completedUnits, 0);
            test.setClock(test.clock + 1);
            TestTrue(TEXT("Ready 200 s after the relight"), fire->getJobView().stateTag == T_Processing_State_Ready);
        });
    });

    Describe("Fuel ends while away", [this](){
        It("delivers only the whole units cooked until the fuel ended and keeps the rest (A95)", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addStackable(TEXT("IronOre"), 50);
            test.build.fixture.addStackable(TEXT("IronIngot"), 50);
            UDA_ProcessingRecipe* smelt = test.addProcessingRecipe(TEXT("SmeltIron"), TEXT("IronOre"), TEXT("IronIngot"), 1, 500, T_Station_Furnace);
            smelt->repeatWhileInputAvailable = true;
            FGuid furnaceId;
            UProcessingComponent* furnace = test.makeCampfire(furnaceId);   // a lit B01 light piece with 1200 s of fuel
            furnace->stationTags.AddTag(T_Station_Furnace);
            test.bag()->addStack(TEXT("IronOre"), 4);
            TestEqual(TEXT("four ores in"), test.processing->insertFromBag(test.player, furnace, processingRef(TEXT("IronOre")), 0, processingSkipChecks()).quantity, 4);
            test.setClock(test.clock + 5000);   // a long absence or a sleep skip
            const FS_ProcessingStationRecord* record = test.processing->findStation(furnaceId);
            TestTrue(TEXT("two whole ingots"), record != nullptr && record->job.completedUnits == 2);
            TestTrue(TEXT("paused at the fuel's end, the third ore keeps 200 s"), record != nullptr && record->job.isPaused && record->job.progressSoFar == 200);
            TestTrue(TEXT("two ores stay in the job"), record != nullptr && record->job.remainingInputCount == 2);
            test.processing->collectJob(test.player, furnace, processingSkipChecks());
            TestEqual(TEXT("two ingots collected"), test.bag()->getTotalQuantity(TEXT("IronIngot")), 2);
        });
    });

    Describe("Repeat and output room", [this](){
        It("idles when its output is full, resumes when collected, and refuses another item", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addHeavy(TEXT("Log"), 1);
            test.build.fixture.addStackable(TEXT("Plank"), 50);
            test.build.fixture.addStackable(TEXT("RawMeat"), 50);
            UDA_ProcessingRecipe* saw = test.addProcessingRecipe(TEXT("SawLog"), TEXT("Log"), TEXT("Plank"), 4, 120, T_Station_Sawmill);
            saw->repeatWhileInputAvailable = true;
            UProcessingComponent* sawmill = test.makeStation(T_Station_Sawmill, nullptr, 1);
            UCarryComponent* carry = UCarryComponent::findFor(test.player);
            FS_InventoryEntry log;
            log.itemId = TEXT("Log");
            log.totalQuantity = 1;
            for(int32 index = 0; index < 2; index++){
                carry->beginCarry(log);
                TestTrue(TEXT("a log from the hands"), test.processing->insertCarried(test.player->GetPawn(), sawmill, processingSkipChecks()).succeeded());
            }
            FProcessingInterruptWatch watch(test.build.fixture.world());
            test.setClock(test.clock + 1000);
            TestTrue(TEXT("one cut, then OutputFull (3.4)"), sawmill->getJobView().completedUnits == 1 && watch.reason == T_Processing_Reason_OutputFull);
            test.bag()->addStack(TEXT("RawMeat"), 1);
            TestTrue(TEXT("another item is refused"), test.processing->insertFromBag(test.player, sawmill, processingRef(TEXT("RawMeat")), 0, processingSkipChecks()).failReason != FGameplayTag());
            test.processing->collectJob(test.player, sawmill, processingSkipChecks());
            TestEqual(TEXT("four planks"), test.bag()->getTotalQuantity(TEXT("Plank")), 4);
            test.setClock(test.clock + 120);
            TestTrue(TEXT("resumed and finished the second log"), sawmill->getJobView().stateTag == T_Processing_State_Ready);
        });
    });

    Describe("Boil", [this](){
        It("turns the whole content of a pot clean and gives the pot back (3.6)", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addStackable(TEXT("UncleanWater"), 10);
            test.build.fixture.addStackable(TEXT("CleanWater"), 10);
            UDA_ItemDefinition* pot = test.build.fixture.addInstanced(TEXT("Pot"), 1, -1.0f);
            pot->categoryTag = T_Item_Category_Container;
            UDA_ProcessingRecipe* boil = test.addProcessingRecipe(TEXT("BoilWater"), TEXT("UncleanWater"), TEXT("CleanWater"), 1, 600, T_Station_HeatSource);
            boil->convertsContainerContents = true;
            FGuid fireId;
            UProcessingComponent* fire = test.makeCampfire(fireId);
            const FS_InventoryEntry potEntry = UBFL_Inventory::makeFreshInstance(test.build.fixture.world(), *pot);
            test.bag()->addInstance(potEntry);
            UInventoryData* water = test.build.fixture.registry()->getContainedInventory(potEntry, true);
            water->addStack(TEXT("UncleanWater"), 3);
            TestTrue(TEXT("the pot goes on the fire, with its water"), test.processing->insertFromBag(test.player, fire, processingRef(TEXT("Pot"), potEntry.instanceId), 1, processingSkipChecks()).succeeded());
            // A save and a load: R01 never saved the pot's content (it is under no World root); Processing's record did.
            FInstancedStruct saved;
            IBPI_SaveParticipant::Execute_getSnapshotForSave(test.processing, saved);
            test.build.fixture.registry()->destroyInventory(potEntry.state.containedInventoryId);
            IBPI_SaveParticipant::Execute_restoreFromSnapshot(test.processing, saved, UProcessingSubsystem::currentSnapshotVersion);
            water = test.build.fixture.registry()->findInventory(potEntry.state.containedInventoryId);
            TestTrue(TEXT("the water came back with the job (PD10)"), water != nullptr && water->getTotalQuantity(TEXT("UncleanWater")) == 3);
            if(water == nullptr){
                return;
            }
            test.setClock(test.clock + 600);
            TestTrue(TEXT("collected"), test.processing->collectJob(test.player, fire, processingSkipChecks()).succeeded());
            TestNotNull(TEXT("the pot is back in the bag"), test.bag()->findInstance(potEntry.instanceId));
            TestEqual(TEXT("three clean water"), water->getTotalQuantity(TEXT("CleanWater")), 3);
            TestEqual(TEXT("no unclean water left (A96)"), water->getTotalQuantity(TEXT("UncleanWater")), 0);
        });
    });

    Describe("Crops", [this](){
        It("counts growing days, never the partial day, waits through Winter, and is harvested", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addStackable(TEXT("Seed_Carrot"), 50);
            test.build.fixture.addStackable(TEXT("Carrot"), 50);
            UDA_ProcessingRecipe* grow = test.addProcessingRecipe(TEXT("GrowCarrot"), TEXT("Seed_Carrot"), TEXT("Carrot"), 3, 0, T_Station_SoilPlot);
            grow->isGrowthType = true;
            grow->growthDays = 2;
            UProcessingComponent* plot = test.makeStation(T_Station_SoilPlot);
            test.processing->testDay = 10;
            test.bag()->addStack(TEXT("Seed_Carrot"), 1);
            TestTrue(TEXT("planted"), test.processing->insertFromBag(test.player, plot, processingRef(TEXT("Seed_Carrot")), 0, processingSkipChecks()).succeeded());
            test.processing->processGrowingDay(11, E_Season::Spring, false, test.clock);
            TestEqual(TEXT("the partial day does not count (S3-F22)"), plot->getJobView().growingDaysLeft, 2);
            test.processing->processGrowingDay(12, E_Season::Spring, false, test.clock);
            TestEqual(TEXT("a Spring day counts"), plot->getJobView().growingDaysLeft, 1);
            test.processing->processGrowingDay(13, E_Season::Winter, false, test.clock);
            TestTrue(TEXT("Winter: paused, nothing counted"), plot->getJobView().stateTag == T_Processing_State_Paused && plot->getJobView().growingDaysLeft == 1);
            test.processing->processGrowingDay(14, E_Season::Fall, false, test.clock);
            TestTrue(TEXT("Fall: Ready (3.2: waits for a harvest)"), plot->getJobView().stateTag == T_Processing_State_Ready);
            test.processing->collectJob(test.player, plot, processingSkipChecks());
            TestEqual(TEXT("three carrots"), test.bag()->getTotalQuantity(TEXT("Carrot")), 3);
        });
    });

    Describe("Spoiled at collection", [this](){
        It("grants the spoiled item when the output's time has passed (3.5)", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addStackable(TEXT("RawFish"), 50);
            UDA_ItemDefinition* cooked = test.build.fixture.addStackable(TEXT("CookedFish"), 50);
            test.build.fixture.addStackable(TEXT("SpoiledFish"), 50);
            cooked->canSpoil = true;
            cooked->spoilTimeHours = 72.0f;
            cooked->spoiledItemId = TEXT("SpoiledFish");
            test.addProcessingRecipe(TEXT("CookFish"), TEXT("RawFish"), TEXT("CookedFish"), 1, 300, T_Station_HeatSource);
            FGuid fireId;
            UProcessingComponent* fire = test.makeCampfire(fireId);
            test.bag()->addStack(TEXT("RawFish"), 1);
            test.processing->insertFromBag(test.player, fire, processingRef(TEXT("RawFish")), 0, processingSkipChecks());
            test.setClock(test.clock + 300);
            test.setClock(test.clock + 72 * 3600);
            test.processing->collectJob(test.player, fire, processingSkipChecks());
            TestEqual(TEXT("no fresh fish"), test.bag()->getTotalQuantity(TEXT("CookedFish")), 0);
            TestEqual(TEXT("the spoiled fish"), test.bag()->getTotalQuantity(TEXT("SpoiledFish")), 1);
        });
    });

    Describe("Losing a station", [this](){
        It("refuses hand demolition while busy, and a destroyed station drops what it held (A92)", [this](){
            FProcessingTestWorld test;
            test.build.fixture.addStackable(TEXT("RawMeat"), 50);
            test.build.fixture.addStackable(TEXT("DriedMeat"), 50);
            test.addProcessingRecipe(TEXT("DryMeat"), TEXT("RawMeat"), TEXT("DriedMeat"), 1, 1000, T_Station_DryingRack);
            FGuid rackId;
            UProcessingComponent* rack = test.makeStation(T_Station_DryingRack, &rackId);
            test.bag()->addStack(TEXT("RawMeat"), 1);
            test.processing->insertFromBag(test.player, rack, processingRef(TEXT("RawMeat")), 0, processingSkipChecks());
            FS_BuildCheckOptions demolish;
            demolish.skipPlayerChecks = true;
            TestFalse(TEXT("busy: hand demolition refused"), test.build.building->requestDemolishPiece(test.player, rackId, demolish).succeeded());
            test.build.building->removePiece(rackId, E_PieceRemovalReason::Destroyed, FGuid());
            const UStubLooseItemSpawner* spawner = test.build.fixture.stub<UStubLooseItemSpawner, UBPI_LooseItemSpawner>();
            TestTrue(TEXT("the meat lies loose"), spawner->spawnedEntries.ContainsByPredicate([](const FS_InventoryEntry& entry){
                return entry.itemId == FName(TEXT("RawMeat")) && entry.totalQuantity == 1;
            }));
            TestEqual(TEXT("the registry is empty"), test.processing->getActiveJobCount(), 0);
        });
    });
}

#endif
