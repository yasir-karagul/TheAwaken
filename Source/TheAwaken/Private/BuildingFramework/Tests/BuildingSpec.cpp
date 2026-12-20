// Doc B01 guide BU14.5: the tier-2 automation of the Building framework (one Describe per section), run in R01's
// fixture world through FBuildingTestWorld. Rows that need a full game (debris damage, input, two players) are PIE checks.
#include "CharacterAnimationFramework/DA_ClimbKind.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingFramework/Tests/BuildingTestWorld.h"
#include "BuildingFramework/BPC_BuildComponent.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingLightPieceActor.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BlueprintDefinition.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "BuildingFramework/03Interfaces/BPI_Buildable.h"
#include "CraftingFramework/Stubs/CraftingStubs.h"
#include "GameFrameworkClassTable/BuildingRegistryCarrierComponent.h"
#include "InteractionFrameworkExtension/03Interfaces/BPI_InteractableToggle.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "NativeGameplayTags.h"

// A blueprint tag that exists only for these tests.
UE_DEFINE_GAMEPLAY_TAG_STATIC(T_Test_Building_Unlock, "Progression.Blueprint.Building.AutomationTest");
UE_DEFINE_GAMEPLAY_TAG_STATIC(T_Test_Building_UnlockTierTwo, "Progression.Blueprint.Building.AutomationTestTierTwo");

namespace BuildingSpecHelpers{
    // The guide's standard pieces: a Ground foundation 300 x 300 x 40 and a Freeform wall 300 x 20 x 250 (origin at the bottom).
    void addStandardPieces(FBuildingTestWorld& test, bool withCost){
        test.addPiece(TEXT("Foundation"), true, FVector(150.0f, 150.0f, 20.0f), 10.0f, 0.0f, withCost ? TArray<FS_BuildMaterialCost>{FS_BuildMaterialCost{TEXT("Stick"), 4}} : TArray<FS_BuildMaterialCost>());
        test.addPiece(TEXT("Wall"), false, FVector(150.0f, 10.0f, 125.0f), 20.0f, 20.0f, withCost ? TArray<FS_BuildMaterialCost>{FS_BuildMaterialCost{TEXT("Stick"), 3}} : TArray<FS_BuildMaterialCost>());
    }

    // A box piece with its tier fields set BEFORE it is registered (the catalog reads them at registration).
    UDA_BuildingPieceDefinition* addTierPiece(FBuildingTestWorld& test, FName pieceId, FName familyId, int32 tierNumber, const FGameplayTag& unlockTag){
        UDA_BuildingPieceDefinition* piece = NewObject<UDA_BuildingPieceDefinition>(test.catalog);
        piece->pieceId = pieceId;
        piece->familyId = familyId;
        piece->tierNumber = tierNumber;
        piece->requiredBlueprintTag = unlockTag;
        piece->attachmentMethod = E_AttachmentMethod::Ground;
        piece->supportBounds = FBox(FVector(-50.0f, -50.0f, 0.0f), FVector(50.0f, 50.0f, 100.0f));
        piece->autoSupportBounds = false;
        test.catalog->registerPiece(piece);
        return piece;
    }

    UInventoryData* bagOf(AInventoryTestPlayerState* player){
        return UPlayerInventoryComponent::findFor(player)->getPersonalInventory();
    }

    FS_BuildCheckOptions noPlayerChecks(){
        FS_BuildCheckOptions options;
        options.skipPlayerChecks = true;
        return options;
    }

    FS_BuildValidationResult tryPlace(FBuildingTestWorld& test, AInventoryTestPlayerState* player, FName pieceId, const FVector& location){
        FS_BuildPlacementRequest request;
        request.definitionId = pieceId;
        request.proposedTransform = FTransform(location);
        FGuid newId;
        return test.building->requestPlacePiece(player, request, newId, noPlayerChecks());
    }
}

using namespace BuildingSpecHelpers;

BEGIN_DEFINE_SPEC(FBuildingSpec, "Awaken.Building", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FBuildingSpec)

void FBuildingSpec::Define(){
    BeforeEach([this](){
        FInventoryTestFixture::expectForeignStartupErrors(*this);
    });

    // ---- Section 5 ----
    Describe("Place (Section 5)", [this](){
        It("places a foundation on the ground as an Anchor, takes the cost, refuses the same spot twice", [this](){
            FBuildingTestWorld test;
            test.fixture.addStackable(TEXT("Stick"), 99);
            test.addPiece(TEXT("Foundation"), true, FVector(150.0f, 150.0f, 20.0f), 10.0f, 0.0f, {FS_BuildMaterialCost{TEXT("Stick"), 4}});
            AInventoryTestPlayerState* player = test.makeBuilder(FVector(0.0f, -400.0f, 100.0f));
            UInventoryData* bag = bagOf(player);
            bag->addStack(TEXT("Stick"), 5);
            const FGuid first = test.place(player, TEXT("Foundation"), FVector::ZeroVector);
            TestTrue(TEXT("placed"), first.IsValid());
            TestEqual(TEXT("4 sticks paid"), bag->getTotalQuantity(TEXT("Stick")), 1);
            const FS_PieceSaveRecord* record = test.building->findPieceRecord(first);
            TestTrue(TEXT("an Anchor"), record != nullptr && record->isAnchor);
            TestEqual(TEXT("score 100"), test.building->getIntegrityScore(first), 100.0f);
            TestNotNull(TEXT("an actor is its view"), test.building->findPieceActor(first));
            bag->addStack(TEXT("Stick"), 4);
            TestFalse(TEXT("the same spot is Overlapping"), test.place(player, TEXT("Foundation"), FVector::ZeroVector).IsValid());
            TestEqual(TEXT("nothing spent on the refusal"), bag->getTotalQuantity(TEXT("Stick")), 5);
        });

        It("refuses missing materials, mid-air pieces and locked pieces with their reason, spending nothing", [this](){
            FBuildingTestWorld test;
            test.fixture.addStackable(TEXT("Stick"), 99);
            addStandardPieces(test, true);
            UDA_BuildingPieceDefinition* locked = test.addPiece(TEXT("Locked"), true, FVector(50.0f, 50.0f, 20.0f), 10.0f, 0.0f, {});
            locked->requiredBlueprintTag = T_Test_Building_Unlock;
            AInventoryTestPlayerState* player = test.makeBuilder(FVector(0.0f, -400.0f, 100.0f));
            UInventoryData* bag = bagOf(player);
            bag->addStack(TEXT("Stick"), 3);
            TestTrue(TEXT("3 sticks for a 4-stick foundation"), tryPlace(test, player, TEXT("Foundation"), FVector::ZeroVector).failReasonTag == T_Building_FailReason_InsufficientMaterials);
            TestEqual(TEXT("nothing spent"), bag->getTotalQuantity(TEXT("Stick")), 3);
            TestTrue(TEXT("a wall in mid-air"), tryPlace(test, player, TEXT("Wall"), FVector(0.0f, 0.0f, 500.0f)).failReasonTag == T_Building_FailReason_NoValidSupport);
            TestTrue(TEXT("a locked piece"), tryPlace(test, player, TEXT("Locked"), FVector(1000.0f, 0.0f, 0.0f)).failReasonTag == T_Building_FailReason_BlueprintLocked);
            test.progression->unlockedTags.AddTag(T_Test_Building_Unlock);
            TestTrue(TEXT("placed once unlocked"), tryPlace(test, player, TEXT("Locked"), FVector(1000.0f, 0.0f, 0.0f)).isValid);
        });

        It("a wall on the foundation scores 100 - 20 and names the foundation as its parent; BD7 refuses a piece that would fall at once", [this](){
            FBuildingTestWorld test;
            addStandardPieces(test, false);
            test.addPiece(TEXT("WeakWall"), false, FVector(150.0f, 10.0f, 125.0f), 45.0f, 20.0f, {});
            AInventoryTestPlayerState* player = test.makeBuilder(FVector(0.0f, -400.0f, 100.0f));
            const FGuid foundation = test.place(player, TEXT("Foundation"), FVector::ZeroVector);
            const FGuid wall = test.place(player, TEXT("Wall"), FVector(0.0f, 0.0f, 40.0f));
            TestEqual(TEXT("wall 80"), test.building->getIntegrityScore(wall), 80.0f);
            const FS_PieceSaveRecord* record = test.building->findPieceRecord(wall);
            TestTrue(TEXT("parent hint is the foundation"), record != nullptr && record->parentPieceId == foundation);
            const FGuid weak = test.place(player, TEXT("WeakWall"), FVector(0.0f, 0.0f, 290.0f));
            TestTrue(TEXT("80 - 45 = 35 stands"), weak.IsValid());
            TestTrue(TEXT("35 - 45 would be 0: NoValidSupport"), tryPlace(test, player, TEXT("WeakWall"), FVector(0.0f, 0.0f, 540.0f)).failReasonTag == T_Building_FailReason_NoValidSupport);
        });
    });

    // ---- Section 6 ----
    Describe("Collapse (Section 6)", [this](){
        It("removing the foundation drops the column above it", [this](){
            FBuildingTestWorld test;
            addStandardPieces(test, false);
            AInventoryTestPlayerState* player = test.makeBuilder(FVector(0.0f, -400.0f, 100.0f));
            const FGuid foundation = test.place(player, TEXT("Foundation"), FVector::ZeroVector);
            const FGuid lower = test.place(player, TEXT("Wall"), FVector(0.0f, 0.0f, 40.0f));
            const FGuid upper = test.place(player, TEXT("Wall"), FVector(0.0f, 0.0f, 290.0f));
            TestEqual(TEXT("lower 80"), test.building->getIntegrityScore(lower), 80.0f);
            TestEqual(TEXT("upper 60"), test.building->getIntegrityScore(upper), 60.0f);
            const FGuid cause = FGuid::NewGuid();
            test.building->removePiece(foundation, E_PieceRemovalReason::Removed, cause);
            test.building->flushIntegrity();
            TestEqual(TEXT("everything fell"), test.building->getPieceCount(), 0);
            TestNull(TEXT("no record for the upper wall"), test.building->findPieceRecord(upper));
        });

        It("a wall braced by two foundations survives losing one", [this](){
            FBuildingTestWorld test;
            addStandardPieces(test, false);
            AInventoryTestPlayerState* player = test.makeBuilder(FVector(0.0f, -400.0f, 100.0f));
            const FGuid left = test.place(player, TEXT("Foundation"), FVector::ZeroVector);
            const FGuid right = test.place(player, TEXT("Foundation"), FVector(300.0f, 0.0f, 0.0f));
            const FGuid wall = test.place(player, TEXT("Wall"), FVector(150.0f, 0.0f, 40.0f));
            TestTrue(TEXT("all placed"), left.IsValid() && right.IsValid() && wall.IsValid());
            test.building->removePiece(left, E_PieceRemovalReason::Removed, FGuid());
            test.building->flushIntegrity();
            TestNotNull(TEXT("the wall stands"), test.building->findPieceRecord(wall));
            TestEqual(TEXT("score unchanged"), test.building->getIntegrityScore(wall), 80.0f);
        });

        It("damage to zero destroys the piece through IBPI_Buildable; a budget of 1 node per frame ends the same", [this](){
            FBuildingTestWorld test;
            addStandardPieces(test, false);
            AInventoryTestPlayerState* player = test.makeBuilder(FVector(0.0f, -400.0f, 100.0f));
            const FGuid foundation = test.place(player, TEXT("Foundation"), FVector::ZeroVector);
            const FGuid lower = test.place(player, TEXT("Wall"), FVector(0.0f, 0.0f, 40.0f));
            test.place(player, TEXT("Wall"), FVector(0.0f, 0.0f, 290.0f));
            ABuildingPieceActor* actor = test.building->findPieceActor(lower);
            TestNotNull(TEXT("the wall has an actor"), actor);
            if(actor == nullptr){
                return;
            }
            UBuildingSettings* settings = GetMutableDefault<UBuildingSettings>();
            const int32 oldBudget = settings->recomputeNodesPerFrame;
            settings->recomputeNodesPerFrame = 1;
            IBPI_Buildable::Execute_applyDamage(actor, 1000.0f, FGameplayTag());
            const bool wasBusy = test.building->isIntegrityBusy();
            test.building->flushIntegrity();
            settings->recomputeNodesPerFrame = oldBudget;
            TestNull(TEXT("the damaged wall is destroyed"), test.building->findPieceRecord(lower));
            TestTrue(TEXT("the recompute or collapse was still pending after the hit"), wasBusy);
            TestFalse(TEXT("nothing pending after flush"), test.building->isIntegrityBusy());
            TestEqual(TEXT("only the foundation is left"), test.building->getPieceCount(), 1);
            TestNotNull(TEXT("the foundation stays"), test.building->findPieceRecord(foundation));
        });
    });

    // ---- Section 7 ----
    Describe("Demolish (Section 7)", [this](){
        It("a manual wall refunds in full; a use or held items refuse; the chain protects a used wall", [this](){
            FBuildingTestWorld test;
            test.fixture.addStackable(TEXT("Stick"), 99);
            addStandardPieces(test, true);
            AInventoryTestPlayerState* player = test.makeBuilder(FVector(0.0f, -400.0f, 100.0f));
            UInventoryData* bag = bagOf(player);
            bag->addStack(TEXT("Stick"), 10);
            const FGuid foundation = test.place(player, TEXT("Foundation"), FVector::ZeroVector);
            const FGuid wall = test.place(player, TEXT("Wall"), FVector(0.0f, 0.0f, 40.0f));
            TestEqual(TEXT("7 sticks paid"), bag->getTotalQuantity(TEXT("Stick")), 3);
            ABuildingPieceActor* wallActor = test.building->findPieceActor(wall);
            TestNotNull(TEXT("the wall has an actor"), wallActor);
            if(wallActor == nullptr){
                return;
            }
            wallActor->registerUse(T_Building_Use_Deposit, wallActor);
            TestTrue(TEXT("in use"), test.building->requestDemolishPiece(player, wall, noPlayerChecks()).failReasonTag == T_Building_FailReason_InUse);
            TestTrue(TEXT("the foundation under a used wall is refused (S4-F03)"), test.building->requestDemolishPiece(player, foundation, noPlayerChecks()).failReasonTag == T_Building_FailReason_InUse);
            wallActor->unregisterUse(T_Building_Use_Deposit, wallActor);
            wallActor->setHolding(T_Building_Use_Deposit, true);
            TestTrue(TEXT("holds items"), test.building->requestDemolishPiece(player, wall, noPlayerChecks()).failReasonTag == T_Building_FailReason_NotEmpty);
            wallActor->setHolding(T_Building_Use_Deposit, false);
            const FS_BuildCommandResult demolished = test.building->requestDemolishPiece(player, wall, noPlayerChecks());
            TestTrue(TEXT("demolished"), demolished.succeeded());
            TestEqual(TEXT("3 sticks back"), bag->getTotalQuantity(TEXT("Stick")), 6);
            TestNull(TEXT("the wall is gone"), test.building->findPieceRecord(wall));
        });

        It("repair costs ceil(cost x missing x 0.5) and restores full; an undamaged piece is NotDamaged", [this](){
            FBuildingTestWorld test;
            test.fixture.addStackable(TEXT("Stick"), 99);
            addStandardPieces(test, true);
            AInventoryTestPlayerState* player = test.makeBuilder(FVector(0.0f, -400.0f, 100.0f));
            UInventoryData* bag = bagOf(player);
            bag->addStack(TEXT("Stick"), 5);
            const FGuid foundation = test.place(player, TEXT("Foundation"), FVector::ZeroVector);
            TestTrue(TEXT("undamaged"), test.building->requestRepairPiece(player, foundation, noPlayerChecks()).failReasonTag == T_Building_FailReason_NotDamaged);
            test.building->damagePiece(foundation, 50.0f, FGameplayTag());
            TestTrue(TEXT("repaired"), test.building->requestRepairPiece(player, foundation, noPlayerChecks()).succeeded());
            TestEqual(TEXT("1 stick paid"), bag->getTotalQuantity(TEXT("Stick")), 0);
            const FS_PieceSaveRecord* record = test.building->findPieceRecord(foundation);
            TestTrue(TEXT("full durability"), record != nullptr && FMath::IsNearlyEqual(record->currentDurability, 100.0f));
        });
    });

    // ---- Section 10 ----
    Describe("Lights (Section 10)", [this](){
        It("a new campfire is unlit and empty; refuel, light, and the fuel follows game time", [this](){
            FBuildingTestWorld test;
            test.fixture.addStackable(TEXT("Stick"), 99);
            UDA_BuildingPieceDefinition* campfire = test.addPiece(TEXT("Campfire"), true, FVector(50.0f, 50.0f, 20.0f), 10.0f, 0.0f, {});
            campfire->emitsLight = true;
            campfire->requiresFuel = true;
            campfire->fuelItemId = TEXT("Stick");
            campfire->fuelBurnDuration = 3600.0f;
            campfire->fuelSecondsPerItem = 1200.0f;
            campfire->pieceActorClass = ABuildingLightPieceActor::StaticClass();
            UDA_BuildingPieceDefinition* lantern = test.addPiece(TEXT("Lantern"), true, FVector(20.0f, 20.0f, 20.0f), 10.0f, 0.0f, {});
            lantern->emitsLight = true;
            lantern->requiresFuel = false;
            lantern->pieceActorClass = ABuildingLightPieceActor::StaticClass();
            AInventoryTestPlayerState* player = test.makeBuilder(FVector(0.0f, -400.0f, 100.0f));
            bagOf(player)->addStack(TEXT("Stick"), 1);
            test.building->testGameTime = 0;
            const FGuid fire = test.place(player, TEXT("Campfire"), FVector::ZeroVector);
            TestTrue(TEXT("placed"), fire.IsValid());
            TestTrue(TEXT("no fuel"), test.building->setLightLit(player, fire, true, noPlayerChecks()).failReasonTag == T_Building_FailReason_NoFuel);
            TestTrue(TEXT("refuelled"), test.building->refuelLight(player, fire, noPlayerChecks()).succeeded());
            TestEqual(TEXT("1200 s of fuel"), test.building->getFuelRemaining(fire), 1200.0f);
            TestTrue(TEXT("lit"), test.building->setLightLit(player, fire, true, noPlayerChecks()).succeeded());
            if(ABuildingPieceActor* actor = test.building->findPieceActor(fire)){
                TestTrue(TEXT("the toggle answers lit (what B10 reads)"), actor->Implements<UBPI_InteractableToggle>() && IBPI_InteractableToggle::Execute_getCurrentState(actor));
            }
            test.building->testGameTime = 600;
            TestEqual(TEXT("600 s left at t=600"), test.building->getFuelRemaining(fire), 600.0f);
            TestTrue(TEXT("put out"), test.building->setLightLit(player, fire, false, noPlayerChecks()).succeeded());
            test.building->testGameTime = 5000;
            TestEqual(TEXT("still 600 while unlit"), test.building->getFuelRemaining(fire), 600.0f);
            const FGuid lamp = test.place(player, TEXT("Lantern"), FVector(500.0f, 0.0f, 0.0f));
            TestTrue(TEXT("an Infinite light lights with no fuel"), test.building->setLightLit(player, lamp, true, noPlayerChecks()).succeeded());
            TestTrue(TEXT("and takes no fuel"), test.building->refuelLight(player, lamp, noPlayerChecks()).failReasonTag == T_Building_FailReason_ItemNotNeeded);
        });
    });

    // ---- Section 11 ----
    Describe("Climb (Section 11)", [this](){
        It("a ladder rests on the ground but supports nothing, and offers a vertical route", [this](){
            FBuildingTestWorld test;
            UDA_BuildingPieceDefinition* ladder = test.addPiece(TEXT("Ladder"), false, FVector(30.0f, 5.0f, 150.0f), 10.0f, 0.0f, {});
            ladder->pieceCategory = E_BuildPieceCategory::Traversal;
            ladder->providesSupport = false;
            ladder->isAnchorCapable = false;
            ladder->bottomAnchor = FVector::ZeroVector;
            ladder->topAnchor = FVector(0.0f, 0.0f, 300.0f);
            ladder->climbSpace = FVector(60.0f, 60.0f, 180.0f);
            ladder->climbKind = TSoftObjectPtr<UDA_ClimbKind>(FSoftObjectPath(TEXT("/Game/Awaken/Character/Climb/DA_ClimbKind_Ladder.DA_ClimbKind_Ladder")));   // only IsNull is read here
            test.addPiece(TEXT("Slab"), false, FVector(40.0f, 40.0f, 10.0f), 10.0f, 0.0f, {});
            AInventoryTestPlayerState* player = test.makeBuilder(FVector(0.0f, -400.0f, 100.0f));
            const FGuid placed = test.place(player, TEXT("Ladder"), FVector::ZeroVector, 90.0f);
            TestTrue(TEXT("placed"), placed.IsValid());
            TestEqual(TEXT("score 100 on the ground (BD35)"), test.building->getIntegrityScore(placed), 100.0f);
            TestTrue(TEXT("a slab only on the ladder"), tryPlace(test, player, TEXT("Slab"), FVector(0.0f, 0.0f, 300.0f)).failReasonTag == T_Building_FailReason_NoValidSupport);
            if(const ABuildingPieceActor* actor = test.building->findPieceActor(placed)){
                FVector bottom, top, facing;
                TestTrue(TEXT("route"), actor->getClimbRoute(bottom, top, facing));
                TestTrue(TEXT("straight up"), FMath::IsNearlyEqual(bottom.X, top.X, 0.1) && FMath::IsNearlyEqual(bottom.Y, top.Y, 0.1) && top.Z > bottom.Z);
            }
        });
    });

    // ---- Section 13 ----
    Describe("Save (Section 13)", [this](){
        It("a round trip keeps ids, scores and the placement counter, and collapses nothing", [this](){
            FBuildingTestWorld test;
            addStandardPieces(test, false);
            AInventoryTestPlayerState* player = test.makeBuilder(FVector(0.0f, -400.0f, 100.0f));
            const FGuid foundation = test.place(player, TEXT("Foundation"), FVector::ZeroVector);
            const FGuid wall = test.place(player, TEXT("Wall"), FVector(0.0f, 0.0f, 40.0f));
            const int64 nextNumber = test.building->getCarrier()->nextPlacementNumber;
            FS_BuildingWorldSnapshot snapshot;
            test.building->getSnapshotForSave(snapshot);
            test.building->clearAll();
            TestEqual(TEXT("cleared"), test.building->getPieceCount(), 0);
            TestTrue(TEXT("restored"), test.building->restoreFromSnapshot(snapshot));
            TestEqual(TEXT("two pieces"), test.building->getPieceCount(), 2);
            TestNotNull(TEXT("same foundation id"), test.building->findPieceRecord(foundation));
            TestEqual(TEXT("same wall score"), test.building->getIntegrityScore(wall), 80.0f);
            TestEqual(TEXT("same placement counter"), test.building->getCarrier()->nextPlacementNumber, nextNumber);
            TestEqual(TEXT("the snapshot holds both pieces"), snapshot.pieces.Num(), 2);
            if(snapshot.pieces.Num() == 0){
                return;
            }
            FS_BuildingWorldSnapshot unknown = snapshot;
            unknown.pieces[0].definitionId = TEXT("NoSuchPiece");
            test.building->clearAll();
            test.building->restoreFromSnapshot(unknown);
            TestTrue(TEXT("the unknown piece is skipped"), test.building->getPieceCount() < 2);
        });
    });

    // ---- Tablet families and tiers (Section 3.4, Step 12; Doc B17 v5, PROPOSED T-1) ----
    Describe("Families and tiers (tablet)", [this](){
        It("groups tiers under one family id, lowest tier first, and gives a plain piece its own family", [this](){
            FBuildingTestWorld test;
            // Registered out of order on purpose: the catalog sorts.
            addTierPiece(test, TEXT("Shelter_II"), TEXT("Shelter"), 2, FGameplayTag());
            addTierPiece(test, TEXT("Shelter_I"), TEXT("Shelter"), 1, FGameplayTag());
            addTierPiece(test, TEXT("Plain"), NAME_None, 1, FGameplayTag());
            const TArray<FS_BuildTierRef> tiers = test.catalog->getFamilyTiers(TEXT("Shelter"));
            TestEqual(TEXT("two tiers in the family"), tiers.Num(), 2);
            if(tiers.Num() == 2){
                TestEqual(TEXT("lowest tier first"), tiers[0].definitionId, FName(TEXT("Shelter_I")));
                TestEqual(TEXT("then tier two"), tiers[1].definitionId, FName(TEXT("Shelter_II")));
            }
            TestEqual(TEXT("a plain piece is its own family, tier 1"), test.catalog->getFamilyTiers(TEXT("Plain")).Num(), 1);
            TestEqual(TEXT("two families"), test.catalog->getAllFamilyIds().Num(), 2);
            TestEqual(TEXT("no tier problem"), test.catalog->getTierProblems().Num(), 0);
        });

        It("reports a repeated tier number and a family that mixes pieces and blueprints", [this](){
            FBuildingTestWorld test;
            addTierPiece(test, TEXT("Hut_A"), TEXT("Hut"), 1, FGameplayTag());
            addTierPiece(test, TEXT("Hut_B"), TEXT("Hut"), 1, FGameplayTag());
            TestEqual(TEXT("both at tier 1: one problem"), test.catalog->getTierProblems().Num(), 1);
            UDA_BlueprintDefinition* blueprint = NewObject<UDA_BlueprintDefinition>(test.catalog);
            blueprint->blueprintId = TEXT("Hut_Blueprint");
            blueprint->familyId = TEXT("Hut");
            blueprint->tierNumber = 3;
            test.catalog->registerBlueprint(blueprint);
            TestEqual(TEXT("a blueprint in a piece family: a second problem"), test.catalog->getTierProblems().Num(), 2);
            test.catalog->resetForTest();
            TestEqual(TEXT("resetForTest clears the problems"), test.catalog->getTierProblems().Num(), 0);
            TestEqual(TEXT("resetForTest clears the families"), test.catalog->getAllFamilyIds().Num(), 0);
        });

        It("never returns a locked tier, and drops a family with no unlocked tier", [this](){
            FBuildingTestWorld test;
            AInventoryTestPlayerState* player = test.makeBuilder(FVector(0.0f, -400.0f, 100.0f));
            UDA_BuildingPieceDefinition* tierOne = addTierPiece(test, TEXT("Wall_I"), TEXT("WallFamily"), 1, T_Test_Building_Unlock);
            addTierPiece(test, TEXT("Wall_II"), TEXT("WallFamily"), 2, T_Test_Building_UnlockTierTwo);
            UBPC_BuildComponent* builder = NewObject<UBPC_BuildComponent>(player);
            TestEqual(TEXT("nothing unlocked: no tier"), builder->getUnlockedTiers(TEXT("WallFamily")).Num(), 0);
            TestEqual(TEXT("nothing unlocked: no family"), builder->getBuildableFamilies().Num(), 0);
            test.progression->unlockedTags.AddTag(T_Test_Building_UnlockTierTwo);
            const TArray<FS_BuildTierRef> onlyTwo = builder->getUnlockedTiers(TEXT("WallFamily"));
            TestEqual(TEXT("only tier II unlocked: one entry"), onlyTwo.Num(), 1);
            if(onlyTwo.Num() == 1){
                TestEqual(TEXT("and it is tier II, tier I stays hidden"), onlyTwo[0].tierNumber, 2);
            }
            test.progression->unlockedTags.AddTag(T_Test_Building_Unlock);
            TestEqual(TEXT("both unlocked: two entries"), builder->getUnlockedTiers(TEXT("WallFamily")).Num(), 2);
            TestEqual(TEXT("the family is now listed"), builder->getBuildableFamilies().Num(), 1);
            tierOne->manuallyBuildable = false;
            TestEqual(TEXT("a slot-only piece is never a tier the player can pick"), builder->getUnlockedTiers(TEXT("WallFamily")).Num(), 1);
        });

        It("reads the live definition: a tag set after registration still locks the tier", [this](){
            FBuildingTestWorld test;
            AInventoryTestPlayerState* player = test.makeBuilder(FVector(0.0f, -400.0f, 100.0f));
            addTierPiece(test, TEXT("Gate_I"), TEXT("GateFamily"), 1, FGameplayTag());
            UDA_BuildingPieceDefinition* tierTwo = addTierPiece(test, TEXT("Gate_II"), TEXT("GateFamily"), 2, FGameplayTag());
            tierTwo->requiredBlueprintTag = T_Test_Building_UnlockTierTwo;   // after registration: the copy in the tier ref is now stale
            UBPC_BuildComponent* builder = NewObject<UBPC_BuildComponent>(player);
            TestEqual(TEXT("tier II is locked although its tag was set after registering"), builder->getUnlockedTiers(TEXT("GateFamily")).Num(), 1);
            test.progression->unlockedTags.AddTag(T_Test_Building_UnlockTierTwo);
            TestEqual(TEXT("unlocked: both tiers"), builder->getUnlockedTiers(TEXT("GateFamily")).Num(), 2);
        });

        It("applies the same rules to blueprint families", [this](){
            FBuildingTestWorld test;
            AInventoryTestPlayerState* player = test.makeBuilder(FVector(0.0f, -400.0f, 100.0f));
            UDA_BlueprintDefinition* tierOne = NewObject<UDA_BlueprintDefinition>(test.catalog);
            tierOne->blueprintId = TEXT("Hut_I");
            tierOne->familyId = TEXT("HutFamily");
            tierOne->tierNumber = 1;
            test.catalog->registerBlueprint(tierOne);
            UDA_BlueprintDefinition* tierTwo = NewObject<UDA_BlueprintDefinition>(test.catalog);
            tierTwo->blueprintId = TEXT("Hut_II");
            tierTwo->familyId = TEXT("HutFamily");
            tierTwo->tierNumber = 2;
            test.catalog->registerBlueprint(tierTwo);
            tierTwo->requiredBlueprintTag = T_Test_Building_UnlockTierTwo;   // set after registration, like the piece test
            UBPC_BuildComponent* builder = NewObject<UBPC_BuildComponent>(player);
            const TArray<FS_BuildTierRef> first = builder->getUnlockedTiers(TEXT("HutFamily"));
            TestEqual(TEXT("one blueprint tier while tier II is locked"), first.Num(), 1);
            if(first.Num() == 1){
                TestTrue(TEXT("flagged as a blueprint"), first[0].isBlueprint);
                TestEqual(TEXT("and it is tier I"), first[0].definitionId, FName(TEXT("Hut_I")));
            }
            test.progression->unlockedTags.AddTag(T_Test_Building_UnlockTierTwo);
            TestEqual(TEXT("two after the unlock"), builder->getUnlockedTiers(TEXT("HutFamily")).Num(), 2);
            TestTrue(TEXT("the family is buildable"), builder->getBuildableFamilies().Contains(FName(TEXT("HutFamily"))));
        });
    });
}

#endif
