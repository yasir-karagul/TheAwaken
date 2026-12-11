// Doc B02 guide CP10.4 / CP10.5: the tier-2 automation of the Checkpoint & Respawn framework, in R01's fixture world.
// One Describe per section. Rows that need a full game (a new pawn through the GameMode, B20's away flow, four players at once,
// R17's vibe scene) are PIE checks (CP10.6).
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CheckpointRespawnFramework/BFL_CheckpointValidation.h"
#include "CheckpointRespawnFramework/CheckpointActor.h"
#include "CheckpointRespawnFramework/CheckpointServices.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "CheckpointRespawnFramework/DeathBagActor.h"
#include "CheckpointRespawnFramework/DeathBagSubsystem.h"
#include "CheckpointRespawnFramework/DownedComponent.h"
#include "CheckpointRespawnFramework/PlayerLifeComponent.h"
#include "CheckpointRespawnFramework/02Tags/T_CheckpointRespawnFramework.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "InteractionCoreFramework/02Tags/T_InteractionCoreFramework.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestCharacter.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"
#include "ItemInventoryFramework/UBFL_InventoryBag.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "SaveFramework/01Structs/S_SaveFramework.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsEngine/BodyInstance.h"
#include "TimerManager.h"

namespace CheckpointSpecHelpers{
    // Builds on FInventoryTestFixture. The fixture put R01's stubs back (CP4.3); B02's own tests need the real services.
    struct FCheckpointTestWorld{
        FInventoryTestFixture fixture;
        UCheckpointSubsystem* checkpoints = nullptr;
        UDeathBagSubsystem* bags = nullptr;

        FCheckpointTestWorld(){
            UWorld* world = fixture.world();
            checkpoints = world->GetSubsystem<UCheckpointSubsystem>();
            bags = world->GetSubsystem<UDeathBagSubsystem>();
            UCheckpointServices::get(world)->registerSeams();   // the real player-state query and bag service
            checkpoints->testForceSinglePlayer = false;          // the fixture has no B20 session: co-op rules
            checkpoints->testForceCoopWithOthers = true;
            // The fixture calls only WorldSettings->NotifyBeginPlay, so UWorld::BeginPlay never runs OnWorldBeginPlay.
            checkpoints->OnWorldBeginPlay(*world);
            // A floor B06's isUsable accepts (top at z = 0). Movable, because a registered Static component refuses
            // SetStaticMesh (the B01 test-floor fix); the new body is pushed into the scene-query structure at once.
            const FTransform floorTransform(FRotator::ZeroRotator, FVector(0.0f, 0.0f, -50.0f), FVector(100.0f, 100.0f, 1.0f));
            AStaticMeshActor* floor = world->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), floorTransform);
            UStaticMeshComponent* floorMesh = floor->GetStaticMeshComponent();
            floorMesh->SetMobility(EComponentMobility::Movable);
            floorMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
            floorMesh->SetCollisionProfileName(TEXT("BlockAll"));
            if(FPhysScene* scene = world->GetPhysicsScene()){
                if(FBodyInstance* body = floorMesh->GetBodyInstance()){
                    if(body->GetPhysicsActor() != nullptr){
                        scene->UpdateActorInAccelerationStructure(body->GetPhysicsActor());
                    }
                }
                scene->Flush();
            }
        }

        // A player with a bag and a stub character standing at `location`.
        AInventoryTestPlayerState* makePlayer(const FVector& location){
            AInventoryTestPlayerState* player = fixture.makePlayer();
            AInventoryTestCharacter* character = fixture.makeCharacterFor(player);
            character->SetActorLocation(location);
            return player;
        }

        FS_CheckpointRecord makeRecord(E_CheckpointType type, const FVector& location, int32 order, FName dungeonId = NAME_None){
            FS_CheckpointRecord record;
            record.checkpointId = FGuid::NewGuid();
            record.checkpointType = type;
            record.transform = FTransform(location);
            record.dungeonId = dungeonId;
            record.placementOrder = order;
            return record;
        }

        // Runs the world's timers (the arrival ladder, the bag retries, the bleed-out) for `seconds` of game time.
        // FTimerManager ticks at most once per engine frame, and no frame passes inside a test, so each step moves the frame on.
        void runTimers(float seconds, float step = 0.1f){
            for(float elapsed = 0.0f; elapsed < seconds; elapsed += step){
                GFrameCounter++;
                fixture.world()->GetTimerManager().Tick(step);
            }
        }
    };
}

using namespace CheckpointSpecHelpers;

BEGIN_DEFINE_SPEC(FCheckpointSpec, "Awaken.Checkpoint", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FCheckpointSpec)

void FCheckpointSpec::Define(){
    BeforeEach([this](){
        FInventoryTestFixture::expectForeignStartupErrors(*this);
    });

    // ---- Section 4 ----
    Describe("Life (Section 4)", [this](){
        It("one replicated owner of the life state: every state but Healthy is incapacitated, and the save gate refuses a Downed player", [this](){
            FCheckpointTestWorld test;
            AInventoryTestPlayerState* player = test.makePlayer(FVector(0.0f, 0.0f, 100.0f));
            UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player);
            TestNotNull(TEXT("the test PlayerState carries the life component"), life);
            if(life == nullptr){
                return;
            }
            UCheckpointServices* services = UCheckpointServices::get(test.fixture.world());
            TestEqual(TEXT("starts Healthy"), life->getLifeState(), E_PlayerLifeState::Healthy);
            TestFalse(TEXT("Healthy is not incapacitated"), services->isIncapacitated_Implementation(player));
            TestFalse(TEXT("a Healthy player with a bag may save"), services->getSaveRefusalReason_Implementation(player).IsValid());
            for(const E_PlayerLifeState state : {E_PlayerLifeState::Downed, E_PlayerLifeState::Restrained, E_PlayerLifeState::Arriving, E_PlayerLifeState::Dead}){
                life->setLifeState(state);
                TestEqual(TEXT("the state is stored"), life->getLifeState(), state);
                TestTrue(TEXT("incapacitated"), services->isIncapacitated_Implementation(player));
            }
            life->setLifeState(E_PlayerLifeState::Downed);
            TestTrue(TEXT("CD19: a Downed player's save is refused NotAllowedInState"), services->getSaveRefusalReason_Implementation(player) == T_Interaction_FailReason_NotAllowedInState);
            life->setLifeState(E_PlayerLifeState::Healthy);
            TestFalse(TEXT("Healthy again"), services->isIncapacitated_Implementation(player));
        });
    });

    // ---- Section 5 ----
    Describe("Downed (Section 5)", [this](){
        It("co-op: lethal damage puts the player Downed, a teammate revives, nobody revives themselves", [this](){
            FCheckpointTestWorld test;
            AInventoryTestPlayerState* player = test.makePlayer(FVector(0.0f, 0.0f, 100.0f));
            AInventoryTestPlayerState* teammate = test.makePlayer(FVector(200.0f, 0.0f, 100.0f));
            APawn* pawn = player->GetPawn();
            FS_HPDepletedMessage message;
            message.victim = pawn;
            UGameplayMessageSubsystem::Get(test.fixture.world()).BroadcastMessage(T_Combat_HPDepleted, message);
            UDownedComponent* downed = UDownedComponent::findOn(pawn);
            TestNotNull(TEXT("the test character carries the Downed component"), downed);
            if(downed == nullptr){
                return;
            }
            TestTrue(TEXT("Downed"), downed->isDowned());
            TestEqual(TEXT("life Downed"), UPlayerLifeComponent::getLifeStateOf(player), E_PlayerLifeState::Downed);
            TestTrue(TEXT("the bleed-out runs (about 60 s)"), downed->getBleedOutTimeRemaining() > 50.0f && downed->getBleedOutTimeRemaining() <= 60.5f);
            FGameplayTag reason;
            TestFalse(TEXT("no self-revive"), downed->canBeRevivedBy(pawn, reason));
            TestTrue(TEXT("revived by the teammate"), downed->reviveFromDowned(teammate->GetPawn()));
            TestFalse(TEXT("no longer Downed"), downed->isDowned());
            TestEqual(TEXT("life Healthy"), UPlayerLifeComponent::getLifeStateOf(player), E_PlayerLifeState::Healthy);
            TestFalse(TEXT("a second revive is refused NotDowned"), downed->canBeRevivedBy(teammate->GetPawn(), reason));
            TestTrue(TEXT("with the NotDowned reason"), reason == T_Checkpoint_FailReason_NotDowned);
        });

        It("the bleed-out ends in a death, and a revive after the end is refused", [this](){
            FCheckpointTestWorld test;
            AInventoryTestPlayerState* player = test.makePlayer(FVector(0.0f, 0.0f, 100.0f));
            AInventoryTestPlayerState* teammate = test.makePlayer(FVector(200.0f, 0.0f, 100.0f));
            UDownedComponent* downed = UDownedComponent::findOn(player->GetPawn());
            if(downed == nullptr){
                AddError(TEXT("no Downed component"));
                return;
            }
            downed->enterDownedState(nullptr, FGameplayTag(), 0.5f);   // a short bleed-out (the CP9.2 duration argument)
            TestTrue(TEXT("Downed"), downed->isDowned());
            test.runTimers(1.0f);
            TestFalse(TEXT("the bleed-out ended"), downed->isDowned());
            FGameplayTag reason;
            TestFalse(TEXT("too late to revive"), downed->reviveFromDowned(teammate->GetPawn()));
            TestNotEqual(TEXT("no longer Downed"), UPlayerLifeComponent::getLifeStateOf(player), E_PlayerLifeState::Downed);
        });

        It("single-player or a lone player: lethal damage is a death at once, no Downed", [this](){
            FCheckpointTestWorld test;
            test.checkpoints->testForceCoopWithOthers = false;
            AInventoryTestPlayerState* player = test.makePlayer(FVector(0.0f, 0.0f, 100.0f));
            FS_HPDepletedMessage message;
            message.victim = player->GetPawn();
            UGameplayMessageSubsystem::Get(test.fixture.world()).BroadcastMessage(T_Combat_HPDepleted, message);
            const UDownedComponent* downed = UDownedComponent::findOn(player->GetPawn());
            TestTrue(TEXT("not Downed"), downed != nullptr && !downed->isDowned());
            TestNotEqual(TEXT("and not Healthy either"), UPlayerLifeComponent::getLifeStateOf(player), E_PlayerLifeState::Healthy);
        });
    });

    // ---- Section 6 ----
    Describe("Respawn (Section 6)", [this](){
        It("a Friendly death leaves the bag at the death spot and brings the player to the nearest Friendly checkpoint, Healthy", [this](){
            FCheckpointTestWorld test;
            const FS_CheckpointRecord nearCheckpoint = test.makeRecord(E_CheckpointType::Friendly, FVector(1000.0f, 0.0f, 0.0f), 1);
            const FS_CheckpointRecord farCheckpoint = test.makeRecord(E_CheckpointType::Friendly, FVector(3000.0f, 0.0f, 0.0f), 0);
            test.checkpoints->setRecordsForTest({nearCheckpoint, farCheckpoint});
            AInventoryTestPlayerState* player = test.makePlayer(FVector(0.0f, 0.0f, 100.0f));
            const FGuid characterId = UPlayerInventoryComponent::findFor(player)->getCharacterId();
            TestTrue(TEXT("has a bag before"), UBFL_InventoryBag::hasBag(player));
            test.checkpoints->forceRespawn(player, E_CheckpointType::Friendly, NAME_None);
            test.runTimers(2.0f);
            const FS_BagInfo bag = test.bags->findBagOwnedBy(characterId);
            TestTrue(TEXT("a bag record lies in the world"), bag.bagId.IsValid());
            TestTrue(TEXT("near the death spot"), FVector::Dist2D(bag.location, FVector::ZeroVector) < 150.0f);
            TestNotNull(TEXT("and has a loaded view"), test.bags->findView(bag.bagId));
            TestFalse(TEXT("the player is Bagless"), UBFL_InventoryBag::hasBag(player));
            TestFalse(TEXT("no longer arriving"), test.checkpoints->isArriving(player));
            TestEqual(TEXT("life Healthy (a Friendly checkpoint)"), UPlayerLifeComponent::getLifeStateOf(player), E_PlayerLifeState::Healthy);
            const APawn* pawn = player->GetPawn();
            TestTrue(TEXT("at the 10 m checkpoint"), pawn != nullptr && FVector::Dist2D(pawn->GetActorLocation(), nearCheckpoint.transform.GetLocation()) < 300.0f);
        });

        It("an Enemy death ends Restrained at the Enemy checkpoint", [this](){
            FCheckpointTestWorld test;
            const FS_CheckpointRecord enemy = test.makeRecord(E_CheckpointType::Enemy, FVector(-1500.0f, 0.0f, 0.0f), 0);
            const FS_CheckpointRecord friendly = test.makeRecord(E_CheckpointType::Friendly, FVector(800.0f, 0.0f, 0.0f), 1);
            test.checkpoints->setRecordsForTest({enemy, friendly});
            AInventoryTestPlayerState* player = test.makePlayer(FVector(0.0f, 0.0f, 100.0f));
            test.checkpoints->forceRespawn(player, E_CheckpointType::Enemy, NAME_None);
            test.runTimers(2.0f);
            const UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player);
            TestTrue(TEXT("Restrained"), life != nullptr && life->getLifeState() == E_PlayerLifeState::Restrained);
            TestTrue(TEXT("at that checkpoint"), life != nullptr && life->getRestrainedCheckpointId() == enemy.checkpointId);
        });
    });

    // ---- Section 7 ----
    Describe("Escape (Section 7)", [this](){
        It("only the player Restrained at this checkpoint can hold the escape, and it frees them", [this](){
            FCheckpointTestWorld test;
            UWorld* world = test.fixture.world();
            ACheckpointActor* here = world->SpawnActor<ACheckpointActor>(ACheckpointActor::StaticClass(), FTransform(FVector(0.0f, 0.0f, 0.0f)));
            ACheckpointActor* elsewhere = world->SpawnActor<ACheckpointActor>(ACheckpointActor::StaticClass(), FTransform(FVector(2000.0f, 0.0f, 0.0f)));
            here->checkpointId = FGuid::NewGuid();
            here->checkpointType = E_CheckpointType::Enemy;
            elsewhere->checkpointId = FGuid::NewGuid();
            AInventoryTestPlayerState* tied = test.makePlayer(FVector(100.0f, 0.0f, 100.0f));
            AInventoryTestPlayerState* other = test.makePlayer(FVector(300.0f, 0.0f, 100.0f));
            UPlayerLifeComponent::findFor(tied)->setLifeState(E_PlayerLifeState::Restrained, nullptr, here->checkpointId);
            TestTrue(TEXT("the tied player sees the escape here"), IBPI_Interactable::Execute_isInteractableBy(here, tied->GetPawn()));
            TestFalse(TEXT("not at another checkpoint"), IBPI_Interactable::Execute_isInteractableBy(elsewhere, tied->GetPawn()));
            TestFalse(TEXT("nobody else sees it"), IBPI_Interactable::Execute_isInteractableBy(here, other->GetPawn()));
            TestEqual(TEXT("a 3 s hold"), IBPI_InteractableHoldToActivate::Execute_getHoldDuration(here, tied->GetPawn()), 3.0f);
            IBPI_InteractableHoldToActivate::Execute_onActivationComplete(here, tied->GetPawn());
            TestEqual(TEXT("free"), UPlayerLifeComponent::getLifeStateOf(tied), E_PlayerLifeState::Healthy);
        });
    });

    // ---- Section 8 ----
    Describe("Bag (Section 8)", [this](){
        It("a detached bag lies in the registry with a view only its owner can pick up, and the pick-up gives it back", [this](){
            FCheckpointTestWorld test;
            AInventoryTestPlayerState* owner = test.makePlayer(FVector(0.0f, 0.0f, 100.0f));
            AInventoryTestPlayerState* stranger = test.makePlayer(FVector(200.0f, 0.0f, 100.0f));
            const FGuid characterId = UPlayerInventoryComponent::findFor(owner)->getCharacterId();
            const FS_BagDetachResult detached = UBFL_InventoryBag::detachBag(owner, FVector(0.0f, 300.0f, 0.0f));
            TestTrue(TEXT("detached"), detached.succeeded());
            const FS_BagInfo bag = test.bags->findBagOwnedBy(characterId);
            TestTrue(TEXT("one record for the owner"), bag.bagId.IsValid() && bag.bagId == detached.bagId);
            ADeathBagActor* view = test.bags->findView(bag.bagId);
            TestNotNull(TEXT("a loaded view"), view);
            if(view == nullptr){
                return;
            }
            TestTrue(TEXT("the owner may pick it up"), IBPI_Interactable::Execute_isInteractableBy(view, owner->GetPawn()));
            TestFalse(TEXT("nobody else"), IBPI_Interactable::Execute_isInteractableBy(view, stranger->GetPawn()));
            IBPI_InteractableHoldToActivate::Execute_onActivationComplete(view, owner->GetPawn());
            TestTrue(TEXT("the owner has a bag again"), UBFL_InventoryBag::hasBag(owner));
            TestFalse(TEXT("the record is gone"), test.bags->findBagOwnedBy(characterId).bagId.IsValid());
        });

        It("a bag in the air settles onto the floor", [this](){
            FCheckpointTestWorld test;
            const FGuid bagId = FGuid::NewGuid();
            TestTrue(TEXT("created"), test.bags->createBag(bagId, FGuid::NewGuid(), FVector(0.0f, 0.0f, 300.0f)));
            test.bags->resettleBag(bagId);
            TestTrue(TEXT("on the floor"), FMath::Abs(test.bags->findBag(bagId).location.Z) < 60.0f);
        });
    });

    // ---- Section 9 ----
    Describe("Save (Section 9)", [this](){
        It("bag records round-trip through the save bridge", [this](){
            FCheckpointTestWorld test;
            const FGuid first = FGuid::NewGuid();
            const FGuid second = FGuid::NewGuid();
            test.bags->createBag(first, FGuid::NewGuid(), FVector(100.0f, 0.0f, 0.0f));
            test.bags->createBag(second, FGuid::NewGuid(), FVector(-100.0f, 0.0f, 0.0f));
            TArray<FS_BagRecord> records;
            test.bags->getBagRecordsForSave(records);
            TestEqual(TEXT("two records"), records.Num(), 2);
            test.bags->deleteBag(first);
            test.bags->deleteBag(second);
            TestEqual(TEXT("empty"), test.bags->getBags().Num(), 0);
            test.bags->restoreBagRecords(records);
            TestEqual(TEXT("two bags again"), test.bags->getBags().Num(), 2);
            TestTrue(TEXT("same ids"), test.bags->findBag(first).bagId == first && test.bags->findBag(second).bagId == second);
            TestTrue(TEXT("with views"), test.bags->findView(first) != nullptr && test.bags->findView(second) != nullptr);
        });

        It("a Restrained player captured and restored is Restrained again at the same checkpoint", [this](){
            FCheckpointTestWorld test;
            const FS_CheckpointRecord enemy = test.makeRecord(E_CheckpointType::Enemy, FVector(500.0f, 0.0f, 0.0f), 0);
            test.checkpoints->setRecordsForTest({enemy});
            AInventoryTestPlayerState* player = test.makePlayer(FVector(500.0f, 100.0f, 100.0f));
            UPlayerLifeComponent::findFor(player)->setLifeState(E_PlayerLifeState::Restrained, nullptr, enemy.checkpointId);
            const FS_HeldLifeState held = test.checkpoints->captureHeldLifeState(player);
            UPlayerLifeComponent::findFor(player)->setLifeState(E_PlayerLifeState::Healthy);
            player->GetPawn()->SetActorLocation(FVector(-2000.0f, 0.0f, 100.0f));
            test.checkpoints->restoreHeldLifeState(player, held);
            const UPlayerLifeComponent* life = UPlayerLifeComponent::findFor(player);
            TestTrue(TEXT("Restrained again at the same checkpoint"), life->getLifeState() == E_PlayerLifeState::Restrained && life->getRestrainedCheckpointId() == enemy.checkpointId);
            TestTrue(TEXT("back at the captured spot"), FVector::Dist2D(player->GetPawn()->GetActorLocation(), FVector(500.0f, 100.0f, 0.0f)) < 50.0f);
        });
    });

    // ---- Section 2 ----
    Describe("Data (Section 2)", [this](){
        It("a Friendly checkpoint inside a dungeon is an error", [this](){
            FCheckpointTestWorld test;
            FS_DungeonDefinitionRow cave;
            cave.dungeonId = TEXT("CaveA");
            cave.regionBoxes.Add(FBox(FVector(-500.0f), FVector(500.0f)));
            test.checkpoints->setDungeonsForTest({cave});
            test.checkpoints->setRecordsForTest({
                test.makeRecord(E_CheckpointType::Friendly, FVector(5000.0f, 0.0f, 0.0f), 0),
                test.makeRecord(E_CheckpointType::Enemy, FVector(0.0f, 0.0f, 0.0f), 1, TEXT("CaveA")),
                test.makeRecord(E_CheckpointType::Friendly, FVector(0.0f, 0.0f, 0.0f), 2, TEXT("CaveA"))});
            TArray<FString> errors;
            // SIM-CHK-001: the data check logs the error this test provokes on purpose; declare it, or the test fails on its own error.
            AddExpectedError(TEXT("is Friendly inside dungeon"), EAutomationExpectedErrorFlags::Contains, 1);
            TestEqual(TEXT("one error"), UBFL_CheckpointValidation::validateWorld(test.fixture.world(), errors), 1);
        });
    });
}

#endif
