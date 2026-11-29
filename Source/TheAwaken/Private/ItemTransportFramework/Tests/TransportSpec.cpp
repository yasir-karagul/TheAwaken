// Doc B09 guide TR13.5: the automation spec of the Item Transport framework.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingFramework/BuildingSubsystem.h"
#include "CarryEncumbranceFramework/UCarryComponent.h"
#include "CarryEncumbranceFramework/Stubs/CarryStubs.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "ItemInventoryFramework/Stubs/InventoryStubs.h"
#include "ItemInventoryFramework/03Interfaces/BPI_LooseItemSpawner.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "SaveFramework/03Interfaces/BPI_SaveParticipant.h"
#include "ItemTransportFramework/TransportSubsystem.h"
#include "ItemTransportFramework/UTransportSettings.h"
#include "ItemTransportFramework/02Tags/T_ItemTransportFramework.h"
#include "ItemTransportFramework/Stubs/TransportStubs.h"
#include "ItemTransportFramework/Tests/TransportTestWorld.h"

namespace TransportSpecHelpers{
    FS_InventoryEntry makeTransportUnit(FName itemId){
        FS_InventoryEntry entry;
        entry.itemId = itemId;
        entry.totalQuantity = 1;
        return entry;
    }

    const UStubLooseItemSpawner* transportLooseSpawner(FTransportTestWorld& test){
        return test.build.fixture.stub<UStubLooseItemSpawner, UBPI_LooseItemSpawner>();
    }

    // The reason of the next Transport.RideEnded on this world.
    struct FTransportRideEndWatch{
        FGameplayMessageListenerHandle handle;
        bool hasEnded = false;
        E_RideEndReason reason = E_RideEndReason::Arrived;

        explicit FTransportRideEndWatch(UWorld* world){
            handle = UGameplayMessageSubsystem::Get(world).RegisterListener<FS_TransportRideMessage>(T_Transport_RideEnded.GetTag(), [this](FGameplayTag channel, const FS_TransportRideMessage& message){
                hasEnded = true;
                reason = message.reason;
            });
        }

        ~FTransportRideEndWatch(){
            handle.Unregister();
        }
    };

    void broadcastTransportHit(UWorld* world, APawn* victim, const FGameplayTag& damageType, float amount, bool isBlocked){
        FS_DamageEvent damageEvent;
        damageEvent.victim = victim;
        damageEvent.amount = amount;
        damageEvent.amountBefore = amount;
        damageEvent.damageTypeTag = damageType;
        damageEvent.isBlocked = isBlocked;
        UGameplayMessageSubsystem::Get(world).BroadcastMessage(T_Combat_DamageApplied, damageEvent);
    }
}

using namespace TransportSpecHelpers;

BEGIN_DEFINE_SPEC(FTransportSpec, "Awaken.Transport", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FTransportSpec)

void FTransportSpec::Define(){
    BeforeEach([this](){
        FInventoryTestFixture::expectForeignStartupErrors(*this);
    });

    Describe("Data and defaults", [this](){
        It("uses the spec defaults, times a line by its length, and is never a save participant", [this](){
            FTransportTestWorld test;
            TestEqual(TEXT("10 m both-ways margin (3.6)"), UTransportSettings::get()->bothWaysHeightMargin, 1000.0f);
            test.addLineType(TEXT("Rope"), 500.0f, 1, false, 4, 3000.0f);
            const FGuid line = test.makeLine(TEXT("Rope"), 2000.0f, 300.0f, 300.0f);
            TestTrue(TEXT("the line was placed"), line.IsValid());
            const FS_TransportLinkState state = test.transport->getLinkState(line);
            TestTrue(TEXT("20 m at 5 m/s is 4 s (A104)"), FMath::IsNearlyEqual(state.traversalDuration, 4.0f, 0.05f));
            TestTrue(TEXT("idle and free"), state.stateTag == T_Transport_State_Idle && state.direction == E_LineDirection::Free);
            TestFalse(TEXT("nothing in transit is ever saved (3.9, A93)"), test.transport->GetClass()->ImplementsInterface(UBPI_SaveParticipant::StaticClass()));
        });
    });

    Describe("Direction", [this](){
        It("runs one way past the margin, both ways at the margin and on an advanced line", [this](){
            FTransportTestWorld test;
            test.build.fixture.addStackable(TEXT("Stick"), 50);
            test.addLineType(TEXT("Slider"), 800.0f, 10, false);
            test.addLineType(TEXT("AdvancedSlider"), 800.0f, 10, true);
            FGuid highEnd;
            FGuid lowEnd;
            const FGuid steep = test.makeLine(TEXT("Slider"), 3000.0f, 1500.0f, 300.0f, &highEnd, &lowEnd);
            test.addStorage(highEnd)->addStack(TEXT("Stick"), 5);
            test.addStorage(lowEnd)->addStack(TEXT("Stick"), 5);
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            TestTrue(TEXT("12 m drop: one way"), !test.transport->getLinkState(steep).runsBothWays);
            TestTrue(TEXT("never up from the lower end"), test.transport->requestSendPacket(steep, test.builder, E_LineEnd::B, options).failReason == T_Transport_FailReason_WrongWay);
            TestTrue(TEXT("down from the higher end"), test.transport->requestSendPacket(steep, test.builder, E_LineEnd::A, options).succeeded());
            const FGuid margin = test.makeLine(TEXT("Slider"), 3000.0f, 1300.0f, 300.0f);
            TestTrue(TEXT("exactly 10 m: both ways (inclusive)"), test.transport->getLinkState(margin).runsBothWays);
            const FGuid advanced = test.makeLine(TEXT("AdvancedSlider"), 3000.0f, 2300.0f, 300.0f);
            TestTrue(TEXT("advanced, 20 m: both ways"), test.transport->getLinkState(advanced).runsBothWays);
        });
    });

    Describe("Storage send", [this](){
        It("sends up to capacity, keeps the rest, and arrives after the traversal time", [this](){
            FTransportTestWorld test;
            test.build.fixture.addStackable(TEXT("Stick"), 50);
            test.addLineType(TEXT("Slider"), 1000.0f, 10, false);
            FGuid endA;
            FGuid endB;
            const FGuid line = test.makeLine(TEXT("Slider"), 3000.0f, 1500.0f, 300.0f, &endA, &endB);
            UInventoryData* start = test.addStorage(endA);
            UInventoryData* target = test.addStorage(endB);
            start->addStack(TEXT("Stick"), 15);
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            const FS_TransportResult sent = test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options);
            TestTrue(TEXT("sent"), sent.succeeded());
            TestEqual(TEXT("capacity 10 in one packet (TD5)"), sent.quantity, 10);
            TestEqual(TEXT("the rest stays (3.2)"), start->getTotalQuantity(TEXT("Stick")), 5);
            TestEqual(TEXT("in transit"), test.transport->getPacketsInTransitTotal(), 1);
            test.advance(2.0);
            TestEqual(TEXT("not yet at 2 s of about 3 s"), target->getTotalQuantity(TEXT("Stick")), 0);
            test.advance(2.0);
            TestEqual(TEXT("arrived in the far storage"), target->getTotalQuantity(TEXT("Stick")), 10);
            TestEqual(TEXT("nothing in transit"), test.transport->getPacketsInTransitTotal(), 0);
        });

        It("takes only what fits, refuses a full far end up front, and lands loose when it fills up on the way", [this](){
            FTransportTestWorld test;
            test.build.fixture.addStackable(TEXT("Stick"), 50);
            test.addLineType(TEXT("Slider"), 1000.0f, 10, false, 2);
            FGuid endA;
            FGuid endB;
            const FGuid line = test.makeLine(TEXT("Slider"), 3000.0f, 1500.0f, 300.0f, &endA, &endB);
            UInventoryData* start = test.addStorage(endA);
            UInventoryData* target = test.addStorage(endB, 4);
            start->addStack(TEXT("Stick"), 20);
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            TestEqual(TEXT("only 4 fit at the far end (TD7)"), test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options).quantity, 4);
            TestTrue(TEXT("the 4 on the way count: full up front"), test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options).failReason == T_Transport_FailReason_DestinationFull);
            TestEqual(TEXT("nothing moved on the refusal"), start->getTotalQuantity(TEXT("Stick")), 16);
            target->addStack(TEXT("Stick"), 4);   // someone filled the far storage while the packet travels
            test.advance(10.0);
            TestEqual(TEXT("still 4 in the far storage"), target->getTotalQuantity(TEXT("Stick")), 4);
            const UStubLooseItemSpawner* spawner = transportLooseSpawner(test);
            TestTrue(TEXT("the 4 lie at the landing spot (ST-06)"), spawner->spawnedEntries.Num() == 1 && spawner->spawnedEntries[0].totalQuantity == 4);
        });

        It("lands loose without far storage, refuses an empty start, and stops at the cap", [this](){
            FTransportTestWorld test;
            test.build.fixture.addStackable(TEXT("Stick"), 50);
            test.addLineType(TEXT("Slider"), 1000.0f, 5, false, 2);
            FGuid endA;
            const FGuid line = test.makeLine(TEXT("Slider"), 3000.0f, 1500.0f, 300.0f, &endA);
            UInventoryData* start = test.addStorage(endA);
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            TestTrue(TEXT("empty start: nothing to send"), test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options).failReason == T_Inventory_FailReason_NotFound);
            start->addStack(TEXT("Stick"), 20);
            TestTrue(TEXT("first"), test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options).succeeded());
            TestTrue(TEXT("second"), test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options).succeeded());
            TestTrue(TEXT("third: CapReached (TD6)"), test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options).failReason == T_Transport_FailReason_CapReached);
            test.advance(10.0);
            const UStubLooseItemSpawner* spawner = transportLooseSpawner(test);
            TestEqual(TEXT("both packets lie loose at the far end (3.8)"), spawner->spawnedEntries.Num(), 2);
        });
    });

    Describe("Direction lock", [this](){
        It("refuses a rider against a packet on a two-way line, and frees the line after arrival (S4-F14)", [this](){
            FTransportTestWorld test;
            test.build.fixture.addStackable(TEXT("Stick"), 50);
            test.addLineType(TEXT("Slider"), 1000.0f, 10, false);
            FGuid endA;
            FGuid endB;
            const FGuid line = test.makeLine(TEXT("Slider"), 3000.0f, 300.0f, 300.0f, &endA, &endB);
            test.addStorage(endA)->addStack(TEXT("Stick"), 3);
            test.addStorage(endB);
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            TestTrue(TEXT("a packet A to B"), test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options).succeeded());
            TestTrue(TEXT("the line is locked A to B"), test.transport->getLinkState(line).direction == E_LineDirection::AToB);
            AInventoryTestPlayerState* rider = test.makePlayerAt(test.pointOn(line, 0.9f) - FVector(0.0f, 0.0f, 150.0f));
            const FVector nearB = test.pointOn(line, 0.95f);   // inside B's end zone: the ride would go to A
            TestTrue(TEXT("a ride toward A is refused InUse"), test.transport->requestRide(line, test.pawnOf(rider), nearB, options).failReason == T_Interaction_FailReason_InUse);
            test.advance(5.0);
            TestTrue(TEXT("free again"), test.transport->getLinkState(line).direction == E_LineDirection::Free);
            TestTrue(TEXT("now the ride starts"), test.transport->requestRide(line, test.pawnOf(rider), nearB, options).succeeded());
        });
    });

    Describe("Carried send", [this](){
        It("sends the active carried item, times a partway send by its share, and refuses a corpse", [this](){
            FTransportTestWorld test;
            test.build.fixture.addHeavy(TEXT("Log"), 1);
            test.addLineType(TEXT("Rope"), 500.0f, 1, false, 4, 3000.0f);
            // Level ends: exactly 30 m, so 6 s at 5 m/s; it runs both ways, and from end A's zone a send goes to B (TD13).
            const FGuid line = test.makeLine(TEXT("Rope"), 3000.0f, 300.0f, 300.0f);
            AInventoryTestPlayerState* player = test.makePlayerAt(test.pointOn(line, 0.0f) + FVector(100.0f, 0.0f, -150.0f));
            UCarryComponent* carry = UCarryComponent::findFor(player);
            carry->beginCarry(makeTransportUnit(TEXT("Log")));
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            TestTrue(TEXT("sent from end A"), test.transport->requestSendCarried(line, test.pawnOf(player), test.pointOn(line, 0.0f), options).succeeded());
            TestFalse(TEXT("the hands are empty (B07 Sent)"), carry->isCarryActive());
            test.advance(5.9);
            TestEqual(TEXT("not before 6 s"), transportLooseSpawner(test)->spawnedEntries.Num(), 0);
            test.advance(0.2);
            TestEqual(TEXT("loose at the far end of a rope without storage (3.8)"), transportLooseSpawner(test)->spawnedEntries.Num(), 1);

            carry->beginCarry(makeTransportUnit(TEXT("Log")));
            const FS_TransportResult middle = test.transport->requestSendCarried(line, test.pawnOf(player), test.pointOn(line, 0.5f), options);
            TestTrue(TEXT("from the middle"), middle.succeeded());
            const TArray<FS_TransportPacket> packets = test.transport->getLinkState(line).packets;
            TestTrue(TEXT("half the time (A100)"), packets.Num() == 1 && FMath::IsNearlyEqual(packets[0].duration, 3.0f, 0.05f));

            AStubCarryableActor* corpse = test.build.fixture.world()->SpawnActor<AStubCarryableActor>();
            carry->beginCarryActor(corpse);
            TestTrue(TEXT("a carried corpse is refused (XQ-S4-03)"), test.transport->requestSendCarried(line, test.pawnOf(player), test.pointOn(line, 0.0f), options).failReason == T_Interaction_FailReason_NotAllowedInState);
            TestTrue(TEXT("and stays in the hands"), carry->isCarryActive());
        });

        It("keeps the item in the hands when the far storage is full, and refuses at the lower end", [this](){
            FTransportTestWorld test;
            test.build.fixture.addHeavy(TEXT("Log"), 1);
            test.addLineType(TEXT("Slider"), 1000.0f, 10, false);
            FGuid endA;
            FGuid endB;
            const FGuid line = test.makeLine(TEXT("Slider"), 3000.0f, 1500.0f, 300.0f, &endA, &endB);
            // A far storage that is full for logs: limit 1, and one log already in it (forced past the rules).
            test.addStorage(endB, 1)->addStackForced(TEXT("Log"), 1, 0);
            AInventoryTestPlayerState* player = test.makePlayerAt(test.pointOn(line, 0.0f) + FVector(100.0f, 0.0f, -150.0f));
            UCarryComponent* carry = UCarryComponent::findFor(player);
            carry->beginCarry(makeTransportUnit(TEXT("Log")));
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            TestTrue(TEXT("DestinationFull up front"), test.transport->requestSendCarried(line, test.pawnOf(player), test.pointOn(line, 0.0f), options).failReason == T_Transport_FailReason_DestinationFull);
            TestTrue(TEXT("still carried (3.11)"), carry->isCarryActive());
            TestTrue(TEXT("at the lower end of a one-way line: WrongWay"), test.transport->requestSendCarried(line, test.pawnOf(player), test.pointOn(line, 1.0f), options).failReason == T_Transport_FailReason_WrongWay);
        });
    });

    Describe("Ride", [this](){
        It("rides from the middle in half the time, one rider at a time, and arrives on its feet at the far end", [this](){
            FTransportTestWorld test;
            test.addLineType(TEXT("Rope"), 500.0f, 1, false, 4, 5000.0f);
            // 40 m along the ground with a 12 m drop: one way, to end B.
            const FGuid line = test.makeLine(TEXT("Rope"), 4000.0f, 1500.0f, 300.0f);
            AInventoryTestPlayerState* rider = test.makePlayerAt(test.pointOn(line, 0.5f) - FVector(0.0f, 0.0f, 300.0f));
            AInventoryTestPlayerState* second = test.makePlayerAt(test.pointOn(line, 0.2f) - FVector(0.0f, 0.0f, 300.0f));
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            FTransportRideEndWatch watch(test.build.fixture.world());
            const float fullTime = test.transport->getLinkState(line).traversalDuration;
            TestTrue(TEXT("boards under the middle of a 40 m rope (A97)"), test.transport->requestRide(line, test.pawnOf(rider), test.pointOn(line, 0.5f), options).succeeded());
            TestEqual(TEXT("RopeRide began"), test.mover->beginCount, 1);
            TestTrue(TEXT("half the traversal time (A100)"), FMath::IsNearlyEqual(test.transport->getLinkState(line).ride.duration, fullTime * 0.5f, 0.05f));
            TestTrue(TEXT("one rider at a time (127d)"), test.transport->requestRide(line, test.pawnOf(second), test.pointOn(line, 0.2f), options).failReason == T_Interaction_FailReason_InUse);
            FVector saved = FVector::ZeroVector;
            TestTrue(TEXT("a save writes the far end (S4-F11)"), test.transport->getSavePositionFor(test.pawnOf(rider), saved) && saved.X > test.pointOn(line, 0.9f).X);
            test.advance(fullTime * 0.5f + 0.1f);
            TestTrue(TEXT("arrived"), watch.hasEnded && watch.reason == E_RideEndReason::Arrived);
            TestFalse(TEXT("placed on its feet, not falling (3.8)"), test.mover->lastFalls);
            TestFalse(TEXT("no longer riding"), test.transport->isRiding(test.pawnOf(rider)));
        });

        It("ends on jump, on attack damage and at zero health, never on a blocked hit or starvation", [this](){
            FTransportTestWorld test;
            test.addLineType(TEXT("Rope"), 500.0f, 1, false, 4, 5000.0f);
            const FGuid line = test.makeLine(TEXT("Rope"), 4000.0f, 1500.0f, 300.0f);
            AInventoryTestPlayerState* rider = test.makePlayerAt(test.pointOn(line, 0.1f) - FVector(0.0f, 0.0f, 300.0f));
            APawn* pawn = test.pawnOf(rider);
            UWorld* world = test.build.fixture.world();
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;

            test.transport->requestRide(line, pawn, test.pointOn(line, 0.1f), options);
            FTransportRideEndWatch jumped(world);
            TestTrue(TEXT("jump lets go"), test.transport->releaseRide(pawn).succeeded());
            TestTrue(TEXT("Jumped, falls (127b)"), jumped.reason == E_RideEndReason::Jumped && test.mover->lastFalls);

            test.transport->requestRide(line, pawn, test.pointOn(line, 0.1f), options);
            FTransportRideEndWatch hit(world);
            broadcastTransportHit(world, pawn, T_DamageType_Melee.GetTag(), 0.0f, true);   // a full block applies 0 (R03 3.7)
            broadcastTransportHit(world, pawn, T_DamageType_Starvation.GetTag(), 5.0f, false);
            TestFalse(TEXT("a fully blocked hit and starvation keep the ride (A94, S5-F33)"), hit.hasEnded);
            broadcastTransportHit(world, pawn, T_DamageType_Melee.GetTag(), 3.0f, true);   // a partial block still does damage
            TestTrue(TEXT("damaging melee ends it, even partly blocked: Damaged"), hit.hasEnded && hit.reason == E_RideEndReason::Damaged);

            test.transport->requestRide(line, pawn, test.pointOn(line, 0.1f), options);
            FTransportRideEndWatch depleted(world);
            FS_HPDepletedMessage message;
            message.victim = pawn;
            UGameplayMessageSubsystem::Get(world).BroadcastMessage(T_Combat_HPDepleted, message);
            TestTrue(TEXT("zero health: HealthZero (S4-F10, B22 starter)"), depleted.hasEnded && depleted.reason == E_RideEndReason::HealthZero);
            TestTrue(TEXT("the line is free at once"), test.transport->getLinkState(line).stateTag == T_Transport_State_Idle);

            test.transport->requestRide(line, pawn, test.pointOn(line, 0.1f), options);
            FTransportRideEndWatch left(world);
            test.transport->handlePlayerLeft(rider);
            TestTrue(TEXT("a dropped connection is placed at the end (127e)"), left.reason == E_RideEndReason::Disconnected && !test.mover->lastFalls);
        });
    });

    Describe("Line removed", [this](){
        It("drops the rider and the packets where they are, protects busy ends, and a regrown tree takes only the line", [this](){
            FTransportTestWorld test;
            test.build.fixture.addStackable(TEXT("Stick"), 50);
            test.addLineType(TEXT("Slider"), 1000.0f, 10, false);
            FGuid endA;
            FGuid endB;
            const FGuid line = test.makeLine(TEXT("Slider"), 4000.0f, 1500.0f, 300.0f, &endA, &endB);
            test.addStorage(endA)->addStack(TEXT("Stick"), 5);
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options);
            AInventoryTestPlayerState* rider = test.makePlayerAt(test.pointOn(line, 0.1f) - FVector(0.0f, 0.0f, 300.0f));
            test.transport->requestRide(line, test.pawnOf(rider), test.pointOn(line, 0.1f), options);

            FS_BuildCheckOptions demolish;
            demolish.skipPlayerChecks = true;
            TestFalse(TEXT("a busy end refuses hand demolition (S4-F16)"), test.build.building->requestDemolishPiece(test.builder, endA, demolish).succeeded());

            test.advance(test.transport->getLinkState(line).traversalDuration * 0.5f);   // the packet is exactly halfway
            const FVector halfway = test.pointOn(line, 0.5f);   // read before the record goes
            FTransportRideEndWatch watch(test.build.fixture.world());
            test.build.building->removePiece(endA, E_PieceRemovalReason::Removed, FGuid());
            TestTrue(TEXT("the rider falls: LineDestroyed"), watch.reason == E_RideEndReason::LineDestroyed && test.mover->lastFalls);
            const UStubLooseItemSpawner* spawner = transportLooseSpawner(test);
            TestEqual(TEXT("the packet dropped loose"), spawner->spawnedEntries.Num(), 1);
            TestTrue(TEXT("at the break point, halfway (ST-06)"), spawner->spawnLocations.Num() == 1 && FMath::IsNearlyEqual(spawner->spawnLocations[0].X, halfway.X, 50.0f));
            TestEqual(TEXT("nothing left in transit"), test.transport->getPacketsInTransitTotal(), 0);

            FGuid treeEndA;
            FGuid treeEndB;
            const FGuid second = test.makeLine(TEXT("Slider"), 4000.0f, 1500.0f, 300.0f, &treeEndA, &treeEndB);
            const FVector middle = test.pointOn(second, 0.5f);
            TestEqual(TEXT("a regrown tree across the middle (3.5)"), test.transport->destroyLinesTouchingBox(FBox::BuildAABB(middle, FVector(100.0f))), 1);
            TestTrue(TEXT("the line is gone"), test.build.building->findLineRecord(second) == nullptr);
            TestTrue(TEXT("both ends stay"), test.build.building->findPieceRecord(treeEndA) != nullptr && test.build.building->findPieceRecord(treeEndB) != nullptr);
        });

        It("discards everything in transit when Building clears its records for a load, and drops nothing (3.9, A93)", [this](){
            FTransportTestWorld test;
            test.build.fixture.addStackable(TEXT("Stick"), 50);
            test.addLineType(TEXT("Slider"), 1000.0f, 10, false);
            FGuid endA;
            const FGuid line = test.makeLine(TEXT("Slider"), 4000.0f, 1500.0f, 300.0f, &endA);
            test.addStorage(endA)->addStack(TEXT("Stick"), 5);
            FS_TransportCheckOptions options;
            options.skipPlayerChecks = true;
            test.transport->requestSendPacket(line, test.builder, E_LineEnd::A, options);
            AInventoryTestPlayerState* rider = test.makePlayerAt(test.pointOn(line, 0.1f) - FVector(0.0f, 0.0f, 300.0f));
            test.transport->requestRide(line, test.pawnOf(rider), test.pointOn(line, 0.1f), options);
            test.build.building->clearAll();   // what restoreFromSnapshot does first (B01 BU13.2, TR4.4)
            TestEqual(TEXT("nothing in transit"), test.transport->getPacketsInTransitTotal(), 0);
            TestEqual(TEXT("lost, not loose: nothing was dropped"), transportLooseSpawner(test)->spawnedEntries.Num(), 0);
            TestFalse(TEXT("the rider is free to ride again"), test.transport->isRiding(test.pawnOf(rider)));
            test.advance(10.0);
            TestEqual(TEXT("and nothing arrives later"), transportLooseSpawner(test)->spawnedEntries.Num(), 0);
        });
    });
}

#endif
