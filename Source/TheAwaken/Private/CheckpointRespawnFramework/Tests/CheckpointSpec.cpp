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
#include "SessionLobbyFramework/SessionHeldLifeBook.h"
#include "CheckpointRespawnFramework/03Interfaces/BPI_AwayDeathResolver.h"
#include "ItemInventoryFramework/InventoryServices.h"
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

    // ---- K34: Doc B20's held life state and IBPI_AwayDeathResolver (B02 CP9.6) ----
    // The fixture's game instance runs USessionSubsystem, which registers its held-life book as the resolver. The test PlayerState has no
    // save identity, so the Downed pawn reports its outcome under the empty id; the book is keyed the same way here.
    Describe("Away (K34)", [this](){
        It("B20's held-life book is the registered IBPI_AwayDeathResolver (no stub)", [this](){
            FCheckpointTestWorld test;
            UObject* seam = test.fixture.services()->getSeam(UBPI_AwayDeathResolver::StaticClass());
            TestTrue(TEXT("the resolver is USessionHeldLifeBook"), Cast<USessionHeldLifeBook>(seam) != nullptr);
        });

        It("a player who left Downed and bled out while away is resolved on the return: the bag drops at the death spot and the respawn runs", [this](){
            FCheckpointTestWorld test;
            const FS_CheckpointRecord friendly = test.makeRecord(E_CheckpointType::Friendly, FVector(1000.0f, 0.0f, 0.0f), 0);
            test.checkpoints->setRecordsForTest({friendly});
            USessionHeldLifeBook* book = Cast<USessionHeldLifeBook>(test.fixture.services()->getSeam(UBPI_AwayDeathResolver::StaticClass()));
            AInventoryTestPlayerState* player = test.makePlayer(FVector(0.0f, 0.0f, 100.0f));
            const FGuid characterId = UPlayerInventoryComponent::findFor(player)->getCharacterId();
            APawn* keptPawn = player->GetPawn();
            UDownedComponent* downed = UDownedComponent::findOn(keptPawn);
            if(book == nullptr || downed == nullptr){
                AddError(TEXT("no held-life book or no Downed component"));
                return;
            }
            downed->enterDownedState(nullptr, FGameplayTag(), 0.5f);
            // The leave (B20 runLeave): capture, hold stored, the pawn is kept without its player.
            book->noteLeave(FString(), test.checkpoints->captureHeldLifeState(player), 600.0);
            keptPawn->SetPlayerState(nullptr);
            test.runTimers(1.0f);   // the kept pawn bleeds out while the player is away
            const FS_HeldLifeEntry* entry = book->find(FString());
            TestTrue(TEXT("the bled-out outcome is stored with the held state"), entry != nullptr && entry->hasOutcome && !entry->outcome.wasRevived);
            TestTrue(TEXT("the player still has the bag while away"), UBFL_InventoryBag::hasBag(player));
            // The return: B20 removes the kept pawn, B06 spawns the restored one (a new PlayerState starts Healthy).
            keptPawn->Destroy();
            AInventoryTestCharacter* returned = test.fixture.makeCharacterFor(player);
            returned->SetActorLocation(FVector(-3000.0f, 0.0f, 100.0f));
            UPlayerLifeComponent::findFor(player)->setLifeState(E_PlayerLifeState::Healthy);
            TestTrue(TEXT("applied on the return"), book->applyOnReturn(FString(), player));
            test.runTimers(2.0f);
            const FS_BagInfo bag = test.bags->findBagOwnedBy(characterId);
            TestTrue(TEXT("the bag lies in the world"), bag.bagId.IsValid());
            TestTrue(TEXT("at the death spot, not at the return spot"), FVector::Dist2D(bag.location, FVector::ZeroVector) < 150.0f);
            TestFalse(TEXT("the player is Bagless: leaving did not escape the bag loss"), UBFL_InventoryBag::hasBag(player));
            TestEqual(TEXT("respawned Healthy at the Friendly checkpoint"), UPlayerLifeComponent::getLifeStateOf(player), E_PlayerLifeState::Healthy);
            TestTrue(TEXT("at the checkpoint"), player->GetPawn() != nullptr && FVector::Dist2D(player->GetPawn()->GetActorLocation(), friendly.transform.GetLocation()) < 300.0f);
            TestNull(TEXT("the entry is used up"), book->find(FString()));
        });

        It("a player who returns before the bleed-out ends is Downed again with the same absolute end", [this](){
            FCheckpointTestWorld test;
            USessionHeldLifeBook* book = NewObject<USessionHeldLifeBook>();
            AInventoryTestPlayerState* player = test.makePlayer(FVector(0.0f, 0.0f, 100.0f));
            APawn* keptPawn = player->GetPawn();
            UDownedComponent* downed = UDownedComponent::findOn(keptPawn);
            if(downed == nullptr){
                AddError(TEXT("no Downed component"));
                return;
            }
            downed->enterDownedState(nullptr, FGameplayTag(), 60.0f);
            book->noteLeave(TEXT("Guest-A"), test.checkpoints->captureHeldLifeState(player), 600.0);
            keptPawn->SetPlayerState(nullptr);
            keptPawn->Destroy();
            test.fixture.makeCharacterFor(player);
            UPlayerLifeComponent::findFor(player)->setLifeState(E_PlayerLifeState::Healthy);
            TestTrue(TEXT("applied (ids are matched case-blind, as B20's slots)"), book->applyOnReturn(TEXT("guest-a"), player));
            const UDownedComponent* again = UDownedComponent::findOn(player->GetPawn());
            TestEqual(TEXT("Downed again"), UPlayerLifeComponent::getLifeStateOf(player), E_PlayerLifeState::Downed);
            TestTrue(TEXT("the bleed-out goes on, not a fresh one"), again != nullptr && again->isDowned() && again->getBleedOutTimeRemaining() > 50.0f && again->getBleedOutTimeRemaining() <= 61.0f);
        });

        It("a kept pawn revived while away comes back Healthy, not Downed", [this](){
            FCheckpointTestWorld test;
            USessionHeldLifeBook* book = Cast<USessionHeldLifeBook>(test.fixture.services()->getSeam(UBPI_AwayDeathResolver::StaticClass()));
            AInventoryTestPlayerState* player = test.makePlayer(FVector(0.0f, 0.0f, 100.0f));
            AInventoryTestPlayerState* teammate = test.makePlayer(FVector(200.0f, 0.0f, 100.0f));
            APawn* keptPawn = player->GetPawn();
            UDownedComponent* downed = UDownedComponent::findOn(keptPawn);
            if(book == nullptr || downed == nullptr){
                AddError(TEXT("no held-life book or no Downed component"));
                return;
            }
            downed->enterDownedState(nullptr, FGameplayTag(), 60.0f);
            book->noteLeave(FString(), test.checkpoints->captureHeldLifeState(player), 600.0);
            keptPawn->SetPlayerState(nullptr);
            TestTrue(TEXT("the teammate revives the kept pawn"), downed->reviveFromDowned(teammate->GetPawn()));
            const FS_HeldLifeEntry* entry = book->find(FString());
            TestTrue(TEXT("the revive is stored"), entry != nullptr && entry->hasOutcome && entry->outcome.wasRevived);
            keptPawn->Destroy();
            test.fixture.makeCharacterFor(player);
            UPlayerLifeComponent::findFor(player)->setLifeState(E_PlayerLifeState::Healthy);
            book->applyOnReturn(FString(), player);
            TestEqual(TEXT("Healthy"), UPlayerLifeComponent::getLifeStateOf(player), E_PlayerLifeState::Healthy);
            const UDownedComponent* now = UDownedComponent::findOn(player->GetPawn());
            TestTrue(TEXT("not Downed"), now == nullptr || !now->isDowned());
        });

        It("an expired hold and an outcome without a hold change nothing", [this](){
            FCheckpointTestWorld test;
            USessionHeldLifeBook* book = NewObject<USessionHeldLifeBook>();
            AInventoryTestPlayerState* player = test.makePlayer(FVector(0.0f, 0.0f, 100.0f));
            FS_HeldLifeState downedState;
            downedState.lifeState = E_PlayerLifeState::Downed;
            book->noteLeave(TEXT("late"), downedState, 0.0);   // the hold already ran out
            TestFalse(TEXT("an expired hold is not applied"), book->applyOnReturn(TEXT("late"), player));
            FS_PendingAwayDeath stray;
            stray.playerIdentity = TEXT("nobody");
            book->storeAwayOutcome_Implementation(stray);
            TestNull(TEXT("an outcome without a hold is dropped"), book->find(TEXT("nobody")));
            TestEqual(TEXT("still Healthy"), UPlayerLifeComponent::getLifeStateOf(player), E_PlayerLifeState::Healthy);
        });

        // K34 gap (decision 2026-12-11): the hold runs out after a bleed-out. The player comes back later from the previous Character
        // file, bag included. The death stays pending (saved with the world) and resolves on that return: the bag exists once.
        It("a bleed-out whose hold ran out stays pending through a save and resolves on the next return", [this](){
            FCheckpointTestWorld test;
            const FS_CheckpointRecord friendly = test.makeRecord(E_CheckpointType::Friendly, FVector(1000.0f, 0.0f, 0.0f), 0);
            test.checkpoints->setRecordsForTest({friendly});
            USessionHeldLifeBook* book = Cast<USessionHeldLifeBook>(test.fixture.services()->getSeam(UBPI_AwayDeathResolver::StaticClass()));
            AInventoryTestPlayerState* player = test.makePlayer(FVector(0.0f, 0.0f, 100.0f));
            const FGuid characterId = UPlayerInventoryComponent::findFor(player)->getCharacterId();
            APawn* keptPawn = player->GetPawn();
            UDownedComponent* downed = UDownedComponent::findOn(keptPawn);
            if(book == nullptr || downed == nullptr){
                AddError(TEXT("no held-life book or no Downed component"));
                return;
            }
            downed->enterDownedState(nullptr, FGameplayTag(), 0.5f);
            book->noteLeave(FString(), test.checkpoints->captureHeldLifeState(player), 600.0);
            keptPawn->SetPlayerState(nullptr);
            test.runTimers(1.0f);   // bleeds out while away
            book->endHold(FString());   // B20's hold timer: the hold ran out with no return
            TestNull(TEXT("the held entry is gone"), book->find(FString()));
            TestTrue(TEXT("the death is pending"), book->hasPendingDeath(FString()));
            TestFalse(TEXT("no bag was made at the bleed-out (it would exist twice)"), test.bags->findBagOwnedBy(characterId).bagId.IsValid());

            // The world save and a later load on another session: FS_SessionSaveRecord carries the pending deaths.
            const TArray<FS_PendingAwayDeath> saved = book->getPendingDeaths();
            TestEqual(TEXT("one pending death saved"), saved.Num(), 1);
            book->reset();
            TestFalse(TEXT("the session end clears memory"), book->hasPendingDeath(FString()));
            book->setPendingDeaths(saved);
            TestTrue(TEXT("restored from the record"), book->hasPendingDeath(FString()));

            // The return, from the previous file: the player still has the bag.
            keptPawn->Destroy();
            AInventoryTestCharacter* returned = test.fixture.makeCharacterFor(player);
            returned->SetActorLocation(FVector(-3000.0f, 0.0f, 100.0f));
            UPlayerLifeComponent::findFor(player)->setLifeState(E_PlayerLifeState::Healthy);
            TestTrue(TEXT("the pending death is applied on the return"), book->applyOnReturn(FString(), player));
            test.runTimers(2.0f);
            const FS_BagInfo bag = test.bags->findBagOwnedBy(characterId);
            TestTrue(TEXT("the bag lies in the world"), bag.bagId.IsValid());
            TestTrue(TEXT("at the death spot"), FVector::Dist2D(bag.location, FVector::ZeroVector) < 150.0f);
            TestFalse(TEXT("the player is Bagless"), UBFL_InventoryBag::hasBag(player));
            TestFalse(TEXT("used once only"), book->hasPendingDeath(FString()));
            TestFalse(TEXT("a second return changes nothing"), book->applyOnReturn(FString(), player));
        });

        It("a revive while away, or Start Again, leaves no pending death", [this](){
            FCheckpointTestWorld test;   // the spec's BeforeEach expects the fixture's startup logs
            USessionHeldLifeBook* book = NewObject<USessionHeldLifeBook>();
            FS_HeldLifeState downedState;
            downedState.lifeState = E_PlayerLifeState::Downed;
            book->noteLeave(TEXT("Revived"), downedState, 600.0);
            FS_PendingAwayDeath revived;
            revived.playerIdentity = TEXT("revived");
            revived.wasRevived = true;
            book->storeAwayOutcome_Implementation(revived);
            book->endHold(TEXT("revived"));
            TestFalse(TEXT("a revive is not a death"), book->hasPendingDeath(TEXT("revived")));

            book->noteLeave(TEXT("Dead"), downedState, 600.0);
            FS_PendingAwayDeath died;
            died.playerIdentity = TEXT("dead");
            book->storeAwayOutcome_Implementation(died);
            TestEqual(TEXT("a save inside the hold already carries the bleed-out"), book->getPendingDeaths().Num(), 1);
            book->endHold(TEXT("DEAD"));
            TestTrue(TEXT("pending (ids case-blind)"), book->hasPendingDeath(TEXT("dead")));
            TestEqual(TEXT("not saved twice"), book->getPendingDeaths().Num(), 1);
            book->clearPendingDeaths();
            TestFalse(TEXT("Start Again clears it"), book->hasPendingDeath(TEXT("dead")));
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
