// Private/CoopTests/CoopTests.cpp
// SIM-TEST-002 and SIM-TEST-003: co-op tests with a real host and real guests (CoopTestHarness.h). They cover what the 2026-12 fix pass changed
// on the network (DECISIONS D2 to D9, FIX-4, FIX-5, FIX-13, FIX-16, FIX-17, FIX-18) and the GameFrameworkClassTable carriers, which had no test.
//
//   Awaken.Coop.Framework.Session          every machine has the GameState carriers and every player; PlayerState rate from data (D5)
//   Awaken.Coop.NetWake.Helper             a write to a sleeping actor is lost without wakeForWrite and arrives with it (FIX-5)
//   Awaken.Coop.NetWake.LooseItem          a loose item sleeps at rest (D2) and every later write reaches the guests (FIX-4, FIX-5)
//   Awaken.Coop.Stats.VitalsOwnerOnly      HP and stamina reach their owner only (D4)
//   Awaken.Coop.Harvest.CutTreesFastArray  cut trees replicate as a fast array: add, change, remove (FIX-17)
//   Awaken.Coop.Building.IntegrityScore    state only on the wire, the score from a guest's request (D8), a sleeping piece wakes on a state change
//   Awaken.Coop.Building.CollapseDebris    a collapse makes debris locally on every machine, nothing replicates (D7)
//   Awaken.Coop.Combat.ArrowLaunch         launch event and local copies; broken arrow local; a surviving arrow drops a loose arrow (D9)
//   Awaken.Coop.Relevance.Players          every machine registers every player body; the local body runs at full rate; a guest picks tiers from
//                                          its own view, the host from every player (FIX-10, D6)
#include "CoopTests/CoopTestHarness.h"
#include "CombatFramework/ProjectilePoolSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "CoopTests/CoopTestNetActor.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingDebrisActor.h"
#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "CombatFramework/AwakenProjectile.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "GameFrameworkClassTable/AwakenGameState.h"
#include "GameFrameworkClassTable/AwakenNetSettings.h"
#include "GameFrameworkClassTable/AwakenNetWake.h"
#include "GameFrameworkClassTable/AwakenPlayerState.h"
#include "GameFrameworkClassTable/AwakenCharacter.h"
#include "GameFrameworkClassTable/RelevanceSettings.h"
#include "GameFrameworkClassTable/RelevanceSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFrameworkClassTable/CutTreesCarrierComponent.h"
#include "ItemInventoryFramework/ALooseItemActor.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "ItemInventoryFramework/UInventorySettings.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "AbilitySystemComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

using namespace AwakenCoop;

namespace{
    constexpr double replicateTimeout = 10.0;   // generous for loopback; a value normally arrives within a few frames

    // ---- small helpers ----

    template<class T>
    T* findByTestId(UWorld* world, const FGuid& id){
        for(T* actor : actorsOf<T>(world)){
            if(actor->testId == id){
                return actor;
            }
        }
        return nullptr;
    }

    ALooseItemActor* findLooseItem(UWorld* world, const FGuid& instanceId){
        for(ALooseItemActor* item : actorsOf<ALooseItemActor>(world)){
            if(item->getEntry().instanceId == instanceId){
                return item;
            }
        }
        return nullptr;
    }

    ABuildingPieceActor* findPiece(UWorld* world, const FGuid& pieceId){
        for(ABuildingPieceActor* piece : actorsOf<ABuildingPieceActor>(world)){
            if(piece->getPieceId() == pieceId){
                return piece;
            }
        }
        return nullptr;
    }

    FGameplayAttribute vitalsAttribute(FName propertyName){
        return FGameplayAttribute(FindFProperty<FProperty>(UAS_CoreVitals::StaticClass(), propertyName));
    }

    float attributeOn(const AAwakenPlayerState* player, FName propertyName){
        const UAbilitySystemComponent* abilitySystem = player != nullptr ? player->GetAbilitySystemComponent() : nullptr;
        bool isFound = false;
        const float value = abilitySystem != nullptr ? abilitySystem->GetGameplayAttributeValue(vitalsAttribute(propertyName), isFound) : -1.0f;
        return isFound ? value : -1.0f;
    }

    // A static, tagged cube on the host only (the host decides placement and arrow hits; guests only draw).
    AStaticMeshActor* spawnHostBlock(FSession& session, const FVector& center, const FVector& scale, FName tag){
        UWorld* world = session.hostWorld();
        FActorSpawnParameters parameters;
        parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        AStaticMeshActor* block = world->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FRotator::ZeroRotator, center, scale), parameters);
        if(block == nullptr){
            return nullptr;
        }
        block->SetReplicates(false);
        UStaticMeshComponent* mesh = block->GetStaticMeshComponent();
        mesh->SetMobility(EComponentMobility::Movable);
        mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
        mesh->SetCollisionProfileName(TEXT("BlockAll"));
        if(!tag.IsNone()){
            block->Tags.Add(tag);
        }
        session.spawned.Add(block);
        return block;
    }

    // The same test definitions in every machine's catalog (static content is identical everywhere, Doc00 5).
    void registerBuildingPieces(FSession& session){
        TArray<UWorld*> worlds{session.hostWorld()};
        for(int32 index = 0; index < session.guestCount; index++){
            worlds.Add(session.guestWorld(index));
        }
        for(UWorld* world : worlds){
            UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(world);
            if(catalog == nullptr){
                continue;
            }
            auto add = [catalog](FName id, bool isGround, const FVector& halfSize, float falloff, float threshold){
                UDA_BuildingPieceDefinition* piece = NewObject<UDA_BuildingPieceDefinition>(catalog);
                piece->pieceId = id;
                piece->attachmentMethod = isGround ? E_AttachmentMethod::Ground : E_AttachmentMethod::FreeformSurface;
                piece->supportBounds = FBox(FVector(-halfSize.X, -halfSize.Y, 0.0f), FVector(halfSize.X, halfSize.Y, halfSize.Z * 2.0f));
                piece->autoSupportBounds = false;
                piece->integrityFalloffPerHop = falloff;
                piece->collapseThreshold = threshold;
                piece->strainedThreshold = threshold + 20.0f;
                piece->manuallyBuildable = true;
                catalog->registerPiece(piece);
            };
            add(TEXT("CoopFoundation"), true, FVector(150.0f, 150.0f, 20.0f), 10.0f, 0.0f);
            add(TEXT("CoopWall"), false, FVector(150.0f, 10.0f, 125.0f), 20.0f, 20.0f);
        }
    }

    void registerArrowItem(FSession& session){
        TArray<UWorld*> worlds{session.hostWorld()};
        for(int32 index = 0; index < session.guestCount; index++){
            worlds.Add(session.guestWorld(index));
        }
        for(UWorld* world : worlds){
            if(UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(world)){
                UDA_ItemDefinition* arrow = NewObject<UDA_ItemDefinition>(catalog);
                arrow->itemId = TEXT("CoopTestArrow");
                arrow->worldMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
                catalog->registerDefinition(arrow);
            }
        }
    }

    // A floating build site 3 m up, 3 m in front of guest 0 as the host sees it: in that guest's request range (D8), clear of every pawn,
    // with a host-only tagged floor (BD36 ground) under it. Places a foundation and two walls (100, 80, 60 with these definitions).
    void addBuildSite(FAutomationTestBase* test, const FSessionRef& session){
        once(test, session, TEXT("build site: definitions and floor"), [](FSession& current){
            registerBuildingPieces(current);
            const APawn* guestPawn = hostPawnOf(current, 0);
            const FVector base = (guestPawn != nullptr ? guestPawn->GetActorLocation() : FVector::ZeroVector) + FVector(300.0f, 0.0f, 300.0f);
            current.points.Add(TEXT("base"), base);
            // A 6 m x 6 m x 0.5 m slab whose top is at base.Z.
            spawnHostBlock(current, base - FVector(0.0f, 0.0f, 25.0f), FVector(6.0f, 6.0f, 0.5f), UBuildingSettings::get()->groundTag);
        });
        wait(test, session, 0.3);   // the floor's body reaches the physics scene before placement queries it
        step(test, session, TEXT("build site: place foundation and two walls on the host"), [test](FSession& current){
            UBuildingSubsystem* building = UBuildingSubsystem::get(current.hostWorld());
            AAwakenPlayerState* hostPlayer = localPlayerState(current.hostWorld());
            if(building == nullptr || hostPlayer == nullptr){
                return false;
            }
            const FVector base = current.points.FindRef(TEXT("base"));
            FS_BuildCheckOptions options;
            options.skipPlayerChecks = true;
            options.skipCost = true;
            options.skipUnlock = true;
            auto place = [&](FName pieceId, const FVector& location) -> FGuid{
                FS_BuildPlacementRequest request;
                request.definitionId = pieceId;
                request.proposedTransform = FTransform(FRotator::ZeroRotator, location);
                FGuid newId;
                const FS_BuildValidationResult result = building->requestPlacePiece(hostPlayer, request, newId, options);
                if(!newId.IsValid()){
                    test->AddError(FString::Printf(TEXT("placing %s failed: %s"), *pieceId.ToString(), *result.failReasonTag.ToString()));
                }
                return newId;
            };
            const FGuid foundation = place(TEXT("CoopFoundation"), base);
            const FGuid wall = place(TEXT("CoopWall"), base + FVector(0.0f, 0.0f, 40.0f));
            const FGuid upper = place(TEXT("CoopWall"), base + FVector(0.0f, 0.0f, 290.0f));
            current.ids.Add(TEXT("foundation"), foundation);
            current.ids.Add(TEXT("wall"), wall);
            current.ids.Add(TEXT("upper"), upper);
            if(!foundation.IsValid() || !wall.IsValid() || !upper.IsValid()){
                current.failed = true;
                return true;
            }
            test->TestEqual(TEXT("host score: foundation 100"), building->getIntegrityScore(foundation), 100.0f);
            test->TestEqual(TEXT("host score: wall 100 - 20"), building->getIntegrityScore(wall), 80.0f);
            test->TestEqual(TEXT("host score: upper wall 80 - 20"), building->getIntegrityScore(upper), 60.0f);
            return true;
        });
        step(test, session, TEXT("build site: every guest has the three pieces"), [](FSession& current){
            for(int32 index = 0; index < current.guestCount; index++){
                for(const FName key : {FName(TEXT("foundation")), FName(TEXT("wall")), FName(TEXT("upper"))}){
                    if(findPiece(current.guestWorld(index), current.ids.FindRef(key)) == nullptr){
                        return false;
                    }
                }
            }
            return true;
        }, replicateTimeout);
    }
}

// ================================================================ GameFrameworkClassTable (SIM-TEST-003)

AWAKEN_COOP_TEST(FAwakenCoopSessionTest, "Awaken.Coop.Framework.Session")

bool FAwakenCoopSessionTest::RunTest(const FString& parameters){
    const FSessionRef session = MakeShared<FSession>();
    start(this, session);
    step(this, session, TEXT("carriers and players on every machine"), [this](FSession& current){
        const int32 players = current.guestCount + 1;
        TArray<UWorld*> worlds{current.hostWorld()};
        for(int32 index = 0; index < current.guestCount; index++){
            worlds.Add(current.guestWorld(index));
        }
        for(UWorld* world : worlds){
            const FString who = world == current.hostWorld() ? TEXT("host") : TEXT("guest");
            const AAwakenGameState* gameState = world->GetGameState<AAwakenGameState>();
            if(!TestNotNull(*FString::Printf(TEXT("%s: AAwakenGameState"), *who), gameState)){
                continue;
            }
            TestNotNull(*FString::Printf(TEXT("%s: cut-trees carrier (Doc02 19.1)"), *who), gameState->getCutTrees());
            TestEqual(*FString::Printf(TEXT("%s: sees every player"), *who), gameState->PlayerArray.Num(), players);
            const AAwakenPlayerState* local = localPlayerState(world);
            if(TestNotNull(*FString::Printf(TEXT("%s: own AAwakenPlayerState"), *who), local)){
                TestNotNull(*FString::Printf(TEXT("%s: own ability system"), *who), local->GetAbilitySystemComponent());
            }
            const APlayerController* controller = localController(world);
            TestTrue(*FString::Printf(TEXT("%s: own pawn"), *who), controller != nullptr && controller->GetPawn() != nullptr);
        }
        // D5 (FIX-16): the PlayerState rate comes from data, not the old fixed 100 Hz.
        const float wantedRate = UAwakenNetSettings::get()->playerStateNetRate;
        for(APlayerState* player : current.hostWorld()->GetGameState()->PlayerArray){
            TestEqual(TEXT("host: PlayerState net rate = playerStateNetRate (D5)"), player->GetNetUpdateFrequency(), wantedRate);
        }
        // Each guest is a client and owns exactly one controller; the host sees one controller per player.
        int32 hostControllers = 0;
        for(FConstPlayerControllerIterator it = current.hostWorld()->GetPlayerControllerIterator(); it; ++it){
            hostControllers++;
        }
        TestEqual(TEXT("host: one controller per player"), hostControllers, players);
        return true;
    });
    finish(this, session);
    return true;
}

// ================================================================ FIX-5: wake before write

AWAKEN_COOP_TEST(FAwakenCoopNetWakeHelperTest, "Awaken.Coop.NetWake.Helper")

// The helper itself, on the smallest actor. The first half is the control: it shows that the session really sleeps the channel, so a test
// that passes here proves the writers below are needed.
bool FAwakenCoopNetWakeHelperTest::RunTest(const FString& parameters){
    const FSessionRef session = MakeShared<FSession>();
    start(this, session);
    once(this, session, TEXT("spawn the test actor on the host"), [](FSession& current){
        ACoopTestNetActor* actor = current.hostWorld()->SpawnActor<ACoopTestNetActor>();
        actor->testId = FGuid::NewGuid();
        current.ids.Add(TEXT("actor"), actor->testId);
        current.spawned.Add(actor);
    });
    step(this, session, TEXT("every guest has the actor"), [](FSession& current){
        for(int32 index = 0; index < current.guestCount; index++){
            if(findByTestId<ACoopTestNetActor>(current.guestWorld(index), current.ids.FindRef(TEXT("actor"))) == nullptr){
                return false;
            }
        }
        return true;
    }, replicateTimeout);
    once(this, session, TEXT("put it to sleep on the network"), [](FSession& current){
        findByTestId<ACoopTestNetActor>(current.hostWorld(), current.ids.FindRef(TEXT("actor")))->SetNetDormancy(DORM_DormantAll);
    });
    wait(this, session, 1.0);
    once(this, session, TEXT("control: write 1 with no wake"), [this](FSession& current){
        ACoopTestNetActor* actor = findByTestId<ACoopTestNetActor>(current.hostWorld(), current.ids.FindRef(TEXT("actor")));
        TestEqual(TEXT("the host actor is dormant"), static_cast<int32>(actor->NetDormancy), static_cast<int32>(DORM_DormantAll));
        actor->value = 1;
    });
    hold(this, session, TEXT("control: a write to a sleeping actor never reaches a guest"), [](FSession& current){
        for(int32 index = 0; index < current.guestCount; index++){
            const ACoopTestNetActor* copy = findByTestId<ACoopTestNetActor>(current.guestWorld(index), current.ids.FindRef(TEXT("actor")));
            if(copy == nullptr || copy->value != 0){
                return false;
            }
        }
        return true;
    }, 2.0);
    once(this, session, TEXT("wakeForWrite, then write 2"), [](FSession& current){
        ACoopTestNetActor* actor = findByTestId<ACoopTestNetActor>(current.hostWorld(), current.ids.FindRef(TEXT("actor")));
        AwakenNet::wakeForWrite(actor);
        actor->value = 2;
    });
    step(this, session, TEXT("the write after wakeForWrite reaches every guest"), [](FSession& current){
        for(int32 index = 0; index < current.guestCount; index++){
            const ACoopTestNetActor* copy = findByTestId<ACoopTestNetActor>(current.guestWorld(index), current.ids.FindRef(TEXT("actor")));
            if(copy == nullptr || copy->value != 2){
                return false;
            }
        }
        return true;
    }, replicateTimeout);
    once(this, session, TEXT("the actor stays dormant after the flush"), [this](FSession& current){
        ACoopTestNetActor* actor = findByTestId<ACoopTestNetActor>(current.hostWorld(), current.ids.FindRef(TEXT("actor")));
        TestEqual(TEXT("dormancy is kept (FlushNetDormancy sends once)"), static_cast<int32>(actor->NetDormancy), static_cast<int32>(DORM_DormantAll));
    });
    finish(this, session);
    return true;
}

AWAKEN_COOP_TEST(FAwakenCoopNetWakeLooseItemTest, "Awaken.Coop.NetWake.LooseItem")

// D2 + FIX-4: a loose item at rest sleeps (no mesh = no physics = at rest at once). FIX-5: reduceQuantity and setEntry wake it first.
bool FAwakenCoopNetWakeLooseItemTest::RunTest(const FString& parameters){
    const FSessionRef session = MakeShared<FSession>();
    start(this, session);
    once(this, session, TEXT("spawn a loose item (5) next to the host"), [this](FSession& current){
        const APawn* hostPawn = hostPawnOf(current, -1);
        const FVector location = (hostPawn != nullptr ? hostPawn->GetActorLocation() : FVector::ZeroVector) + FVector(200.0f, 0.0f, 0.0f);
        ALooseItemActor* item = current.hostWorld()->SpawnActor<ALooseItemActor>(location, FRotator::ZeroRotator);
        FS_InventoryEntry entry;
        entry.itemId = TEXT("CoopTestItem");
        entry.totalQuantity = 5;
        entry.instanceId = FGuid::NewGuid();
        item->setEntry(entry);
        current.ids.Add(TEXT("item"), entry.instanceId);
        current.spawned.Add(item);
        const UInventorySettings* settings = UInventorySettings::get();
        TestEqual(TEXT("moving rate from data (D2)"), item->GetNetUpdateFrequency(), settings->looseItemMovingNetRate);
        if(settings->looseItemCullDistanceCm > 0.0f){
            TestEqual(TEXT("cull distance from data (D3)"), item->GetNetCullDistanceSquared(), static_cast<float>(FMath::Square(settings->looseItemCullDistanceCm)));
        }
    });
    step(this, session, TEXT("the item sleeps on the host and every guest has 5"), [](FSession& current){
        const ALooseItemActor* item = findLooseItem(current.hostWorld(), current.ids.FindRef(TEXT("item")));
        if(item == nullptr || item->NetDormancy != DORM_DormantAll){
            return false;
        }
        for(int32 index = 0; index < current.guestCount; index++){
            const ALooseItemActor* copy = findLooseItem(current.guestWorld(index), current.ids.FindRef(TEXT("item")));
            if(copy == nullptr || copy->getEntry().totalQuantity != 5){
                return false;
            }
        }
        return true;
    }, replicateTimeout);
    wait(this, session, 0.5);
    once(this, session, TEXT("partial pick-up while asleep: reduceQuantity(2)"), [](FSession& current){
        findLooseItem(current.hostWorld(), current.ids.FindRef(TEXT("item")))->reduceQuantity(2);
    });
    step(this, session, TEXT("every guest sees 3"), [](FSession& current){
        for(int32 index = 0; index < current.guestCount; index++){
            const ALooseItemActor* copy = findLooseItem(current.guestWorld(index), current.ids.FindRef(TEXT("item")));
            if(copy == nullptr || copy->getEntry().totalQuantity != 3){
                return false;
            }
        }
        return true;
    }, replicateTimeout);
    once(this, session, TEXT("still asleep, then setEntry(9)"), [this](FSession& current){
        ALooseItemActor* item = findLooseItem(current.hostWorld(), current.ids.FindRef(TEXT("item")));
        TestEqual(TEXT("the item went back to sleep after the write"), static_cast<int32>(item->NetDormancy), static_cast<int32>(DORM_DormantAll));
        FS_InventoryEntry entry = item->getEntry();
        entry.totalQuantity = 9;
        item->setEntry(entry);
    });
    step(this, session, TEXT("every guest sees 9"), [](FSession& current){
        for(int32 index = 0; index < current.guestCount; index++){
            const ALooseItemActor* copy = findLooseItem(current.guestWorld(index), current.ids.FindRef(TEXT("item")));
            if(copy == nullptr || copy->getEntry().totalQuantity != 9){
                return false;
            }
        }
        return true;
    }, replicateTimeout);
    once(this, session, TEXT("full pick-up: reduceQuantity(9) destroys it"), [](FSession& current){
        findLooseItem(current.hostWorld(), current.ids.FindRef(TEXT("item")))->reduceQuantity(9);
    });
    step(this, session, TEXT("the sleeping item is gone on every guest"), [](FSession& current){
        for(int32 index = 0; index < current.guestCount; index++){
            if(findLooseItem(current.guestWorld(index), current.ids.FindRef(TEXT("item"))) != nullptr){
                return false;
            }
        }
        return true;
    }, replicateTimeout);
    finish(this, session);
    return true;
}

// ================================================================ D4: owner-only vitals (Stats had no test, SIM-TEST-003)

AWAKEN_COOP_TEST(FAwakenCoopVitalsOwnerOnlyTest, "Awaken.Coop.Stats.VitalsOwnerOnly")

bool FAwakenCoopVitalsOwnerOnlyTest::RunTest(const FString& parameters){
    const FSessionRef session = MakeShared<FSession>();
    // Values no machine would have by chance; current = max, so regeneration cannot move them while the test waits.
    static const float testHP = 257.0f;
    static const float testStamina = 143.0f;
    start(this, session);
    once(this, session, TEXT("host sets guest 0's and its own HP and stamina"), [](FSession& current){
        const int32 guestId = localPlayerState(current.guestWorld(0))->GetPlayerId();
        current.numbers.Add(TEXT("guestId"), guestId);
        current.numbers.Add(TEXT("hostId"), localPlayerState(current.hostWorld())->GetPlayerId());
        for(AAwakenPlayerState* player : {playerStateById(current.hostWorld(), guestId), localPlayerState(current.hostWorld())}){
            UAbilitySystemComponent* abilitySystem = player->GetAbilitySystemComponent();
            abilitySystem->SetNumericAttributeBase(vitalsAttribute(GET_MEMBER_NAME_CHECKED(UAS_CoreVitals, maxHP)), testHP);
            abilitySystem->SetNumericAttributeBase(vitalsAttribute(GET_MEMBER_NAME_CHECKED(UAS_CoreVitals, currentHP)), testHP);
            abilitySystem->SetNumericAttributeBase(vitalsAttribute(GET_MEMBER_NAME_CHECKED(UAS_CoreVitals, maxStamina)), testStamina);
            abilitySystem->SetNumericAttributeBase(vitalsAttribute(GET_MEMBER_NAME_CHECKED(UAS_CoreVitals, currentStamina)), testStamina);
            player->ForceNetUpdate();
        }
    });
    step(this, session, TEXT("guest 0 (the owner) receives its HP and stamina"), [](FSession& current){
        const AAwakenPlayerState* own = localPlayerState(current.guestWorld(0));
        return attributeOn(own, GET_MEMBER_NAME_CHECKED(UAS_CoreVitals, currentHP)) == testHP
            && attributeOn(own, GET_MEMBER_NAME_CHECKED(UAS_CoreVitals, maxHP)) == testHP
            && attributeOn(own, GET_MEMBER_NAME_CHECKED(UAS_CoreVitals, currentStamina)) == testStamina
            && attributeOn(own, GET_MEMBER_NAME_CHECKED(UAS_CoreVitals, maxStamina)) == testStamina;
    }, replicateTimeout);
    hold(this, session, TEXT("guest 1 never receives guest 0's or the host's HP and stamina (COND_OwnerOnly)"), [](FSession& current){
        UWorld* other = current.guestWorld(1);
        for(const FName key : {FName(TEXT("guestId")), FName(TEXT("hostId"))}){
            const AAwakenPlayerState* copy = playerStateById(other, static_cast<int32>(current.numbers.FindRef(key)));
            if(copy == nullptr){
                return false;
            }
            for(const FName attribute : {GET_MEMBER_NAME_CHECKED(UAS_CoreVitals, currentHP), GET_MEMBER_NAME_CHECKED(UAS_CoreVitals, maxHP)}){
                if(attributeOn(copy, attribute) == testHP){
                    return false;
                }
            }
            for(const FName attribute : {GET_MEMBER_NAME_CHECKED(UAS_CoreVitals, currentStamina), GET_MEMBER_NAME_CHECKED(UAS_CoreVitals, maxStamina)}){
                if(attributeOn(copy, attribute) == testStamina){
                    return false;
                }
            }
        }
        // Guest 0 does not get the host's either.
        const AAwakenPlayerState* hostCopy = playerStateById(current.guestWorld(0), static_cast<int32>(current.numbers.FindRef(TEXT("hostId"))));
        return hostCopy != nullptr && attributeOn(hostCopy, GET_MEMBER_NAME_CHECKED(UAS_CoreVitals, currentHP)) != testHP
            && attributeOn(hostCopy, GET_MEMBER_NAME_CHECKED(UAS_CoreVitals, currentStamina)) != testStamina;
    }, 2.0);
    finish(this, session);
    return true;
}

// ================================================================ FIX-17: cut trees as a fast array

AWAKEN_COOP_TEST(FAwakenCoopCutTreesTest, "Awaken.Coop.Harvest.CutTreesFastArray")

bool FAwakenCoopCutTreesTest::RunTest(const FString& parameters){
    const FSessionRef session = MakeShared<FSession>();
    const TSharedRef<TArray<FS_CutTreeView>> original = MakeShared<TArray<FS_CutTreeView>>();
    const TSharedRef<TArray<FS_CutTreeView>> wanted = MakeShared<TArray<FS_CutTreeView>>();

    auto makeView = [](const FGuid& id, E_TreeState state, int32 stage){
        FS_CutTreeView view;
        view.treeId = id;
        view.state = state;
        view.stage = stage;
        return view;
    };
    // Every guest's list equals `wanted` (as a set: a fast array keeps no order guarantee).
    auto guestsMatch = [wanted](FSession& current){
        for(int32 index = 0; index < current.guestCount; index++){
            const AAwakenGameState* gameState = current.guestWorld(index)->GetGameState<AAwakenGameState>();
            const UCutTreesCarrierComponent* carrier = gameState != nullptr ? gameState->getCutTrees() : nullptr;
            if(carrier == nullptr || carrier->getCutTrees().Num() != wanted->Num()){
                return false;
            }
            for(const FS_CutTreeView& view : *wanted){
                const FS_CutTreeView* found = carrier->getCutTrees().FindByPredicate([&view](const FS_CutTreeView& other){
                    return other.treeId == view.treeId;
                });
                if(found == nullptr || found->state != view.state || found->stage != view.stage){
                    return false;
                }
            }
        }
        return true;
    };
    auto hostCarrier = [](FSession& current){
        return current.hostWorld()->GetGameState<AAwakenGameState>()->getCutTrees();
    };

    start(this, session);
    once(this, session, TEXT("host cuts three trees"), [=](FSession& current){
        UCutTreesCarrierComponent* carrier = hostCarrier(current);
        *original = carrier->getCutTrees();
        current.ids.Add(TEXT("a"), FGuid::NewGuid());
        current.ids.Add(TEXT("b"), FGuid::NewGuid());
        current.ids.Add(TEXT("c"), FGuid::NewGuid());
        *wanted = *original;
        wanted->Add(makeView(current.ids[TEXT("a")], E_TreeState::Stump, 0));
        wanted->Add(makeView(current.ids[TEXT("b")], E_TreeState::Stump, 0));
        wanted->Add(makeView(current.ids[TEXT("c")], E_TreeState::RootRemoved, 0));
        carrier->setCutTrees(*wanted);
        current.cleanups.Add([original, hostCarrier, &current](){
            if(current.hostWorld() != nullptr){
                hostCarrier(current)->setCutTrees(*original);   // leave the host's list as it was
            }
        });
    });
    step(this, session, TEXT("every guest has the three entries"), guestsMatch, replicateTimeout);
    once(this, session, TEXT("host: tree a regrows to stage 2, b is removed (regrown)"), [=](FSession& current){
        *wanted = *original;
        wanted->Add(makeView(current.ids[TEXT("c")], E_TreeState::RootRemoved, 0));
        wanted->Add(makeView(current.ids[TEXT("a")], E_TreeState::Stump, 2));   // a different order than before, on purpose
        hostCarrier(current)->setCutTrees(*wanted);
    });
    step(this, session, TEXT("every guest has the change and the removal"), guestsMatch, replicateTimeout);
    once(this, session, TEXT("host: back to the original list"), [=](FSession& current){
        *wanted = *original;
        hostCarrier(current)->setCutTrees(*wanted);
    });
    step(this, session, TEXT("every guest is back to the original list"), guestsMatch, replicateTimeout);
    finish(this, session);
    return true;
}

// ================================================================ D8 + FIX-5 on placed pieces

AWAKEN_COOP_TEST(FAwakenCoopIntegrityScoreTest, "Awaken.Coop.Building.IntegrityScore")

bool FAwakenCoopIntegrityScoreTest::RunTest(const FString& parameters){
    const FSessionRef session = MakeShared<FSession>();
    start(this, session);
    addBuildSite(this, session);
    step(this, session, TEXT("the placed pieces sleep on the host (B01-07)"), [](FSession& current){
        for(const FName key : {FName(TEXT("foundation")), FName(TEXT("wall")), FName(TEXT("upper"))}){
            const ABuildingPieceActor* piece = findPiece(current.hostWorld(), current.ids.FindRef(key));
            if(piece == nullptr || piece->NetDormancy != DORM_DormantAll){
                return false;
            }
        }
        return true;
    }, replicateTimeout);
    once(this, session, TEXT("the score is not on the wire"), [this](FSession& current){
        const FGuid wall = current.ids.FindRef(TEXT("wall"));
        const ABuildingPieceActor* hostPiece = findPiece(current.hostWorld(), wall);
        TestEqual(TEXT("host actor score 80"), hostPiece->getIntegrityScore_Implementation(), 80.0f);
        for(int32 index = 0; index < current.guestCount; index++){
            const ABuildingPieceActor* copy = findPiece(current.guestWorld(index), wall);
            TestEqual(TEXT("guest actor has no replicated score (D8)"), copy->getIntegrityScore_Implementation(), 0.0f);
            TestEqual(TEXT("guest actor has the state: Stable"), static_cast<int32>(copy->getIntegrityState()), static_cast<int32>(E_PieceIntegrityState::Stable));
        }
        // Before any answer, guest 0's subsystem estimates from the state (Stable = 100) and asks the host.
        const UBuildingSubsystem* guestBuilding = UBuildingSubsystem::get(current.guestWorld(0));
        TestEqual(TEXT("guest 0: first read is the estimate from the state"), guestBuilding->getIntegrityScore(wall), 100.0f);
    });
    step(this, session, TEXT("guest 0 asks the host and gets the real scores (80, 60)"), [](FSession& current){
        const UBuildingSubsystem* guestBuilding = UBuildingSubsystem::get(current.guestWorld(0));
        const float wall = guestBuilding->getIntegrityScore(current.ids.FindRef(TEXT("wall")));     // each read re-asks until an answer is cached
        const float upper = guestBuilding->getIntegrityScore(current.ids.FindRef(TEXT("upper")));
        return FMath::IsNearlyEqual(wall, 80.0f) && FMath::IsNearlyEqual(upper, 60.0f);
    }, replicateTimeout);
    once(this, session, TEXT("guest 1 did not ask, so it has no answer"), [this](FSession& current){
        // Only the asking guest gets an answer (the RPC is owner-only). Guest 1's first read is still the estimate.
        const UBuildingSubsystem* otherBuilding = UBuildingSubsystem::get(current.guestWorld(1));
        TestEqual(TEXT("guest 1: estimate, not guest 0's answer"), otherBuilding->getIntegrityScore(current.ids.FindRef(TEXT("upper"))), 100.0f);
    });
    once(this, session, TEXT("host: the sleeping upper wall becomes Strained"), [this](FSession& current){
        ABuildingPieceActor* piece = findPiece(current.hostWorld(), current.ids.FindRef(TEXT("upper")));
        TestEqual(TEXT("asleep before the change"), static_cast<int32>(piece->NetDormancy), static_cast<int32>(DORM_DormantAll));
        piece->setIntegrity(25.0f, E_PieceIntegrityState::Strained);   // what syncIntegrityToActor does after a recompute
    });
    step(this, session, TEXT("every guest sees Strained (the state change woke the piece)"), [](FSession& current){
        for(int32 index = 0; index < current.guestCount; index++){
            const ABuildingPieceActor* copy = findPiece(current.guestWorld(index), current.ids.FindRef(TEXT("upper")));
            if(copy == nullptr || copy->getIntegrityState() != E_PieceIntegrityState::Strained){
                return false;
            }
        }
        return true;
    }, replicateTimeout);
    finish(this, session);
    return true;
}

// ================================================================ D7: local collapse debris

AWAKEN_COOP_TEST(FAwakenCoopCollapseDebrisTest, "Awaken.Coop.Building.CollapseDebris")

bool FAwakenCoopCollapseDebrisTest::RunTest(const FString& parameters){
    const FSessionRef session = MakeShared<FSession>();
    // One list of spawned debris per machine: [0] host, [1..] guests.
    const TSharedRef<TArray<TSharedRef<TArray<TWeakObjectPtr<AActor>>>>> debris = MakeShared<TArray<TSharedRef<TArray<TWeakObjectPtr<AActor>>>>>();
    const TSharedRef<int32> hostReplicatedDebris = MakeShared<int32>(0);
    start(this, session);
    addBuildSite(this, session);
    once(this, session, TEXT("cosmetic rules on the host, watch for debris everywhere"), [debris](FSession& current){
        ensureCosmeticRules(current.hostWorld());
        debris->Add(recordSpawns(current, current.hostWorld(), ABuildingDebrisActor::StaticClass()));
        for(int32 index = 0; index < current.guestCount; index++){
            debris->Add(recordSpawns(current, current.guestWorld(index), ABuildingDebrisActor::StaticClass()));
        }
    });
    once(this, session, TEXT("host removes the foundation: both walls collapse"), [](FSession& current){
        UBuildingSubsystem::get(current.hostWorld())->removePiece(current.ids.FindRef(TEXT("foundation")), E_PieceRemovalReason::Removed, FGuid::NewGuid());
    });
    step(this, session, TEXT("every machine has spawned two debris actors of its own"), [debris](FSession& current){
        for(const TSharedRef<TArray<TWeakObjectPtr<AActor>>>& list : *debris){
            if(list->Num() < 2){
                return false;
            }
        }
        return true;
    }, replicateTimeout);
    once(this, session, TEXT("debris is local and the pieces are gone"), [this, debris](FSession& current){
        for(int32 machine = 0; machine < debris->Num(); machine++){
            const FString who = machine == 0 ? TEXT("host") : FString::Printf(TEXT("guest %d"), machine - 1);
            TestEqual(*FString::Printf(TEXT("%s: one debris per collapsed wall (the removed foundation makes none)"), *who), (*debris)[machine]->Num(), 2);
            for(const TWeakObjectPtr<AActor>& actor : *(*debris)[machine]){
                if(actor.IsValid()){
                    TestFalse(*FString::Printf(TEXT("%s: debris does not replicate (D7 rule 3)"), *who), actor->GetIsReplicated());
                    TestEqual(*FString::Printf(TEXT("%s: debris was spawned on this machine"), *who), static_cast<int32>(actor->GetLocalRole()), static_cast<int32>(ROLE_Authority));
                }
            }
        }
    });
    step(this, session, TEXT("the three pieces are gone on every guest"), [](FSession& current){
        for(int32 index = 0; index < current.guestCount; index++){
            for(const FName key : {FName(TEXT("foundation")), FName(TEXT("wall")), FName(TEXT("upper"))}){
                if(findPiece(current.guestWorld(index), current.ids.FindRef(key)) != nullptr){
                    return false;
                }
            }
        }
        return true;
    }, replicateTimeout);
    finish(this, session);
    return true;
}

// ================================================================ D9: arrows

AWAKEN_COOP_TEST(FAwakenCoopArrowLaunchTest, "Awaken.Coop.Combat.ArrowLaunch")

bool FAwakenCoopArrowLaunchTest::RunTest(const FString& parameters){
    const FSessionRef session = MakeShared<FSession>();
    struct FWatch{
        TArray<TSharedRef<TArray<FS_CosmeticEvent>>> events;               // [0] host, [1..] guests
        TArray<TSharedRef<TArray<TWeakObjectPtr<AActor>>>> projectiles;    // AAwakenProjectile spawned per machine
        TArray<int32> replicatedProjectiles;                                // at spawn time, per machine
        TArray<TSharedRef<TArray<TWeakObjectPtr<AActor>>>> meshActors;     // AStaticMeshActor spawned per machine (the broken arrow)
        TArray<TSharedRef<TArray<TWeakObjectPtr<AActor>>>> looseItems;     // ALooseItemActor per machine
        TArray<int32> spawnedBeforeSecondShot;                              // D9 pooling: per machine, just before the second shot
        TArray<int32> pooledBeforeSecondShot;
    };
    const TSharedRef<FWatch> watch = MakeShared<FWatch>();
    // Shot straight down from 20 m above the host onto a 2 m host-only block whose top is 4 m above the host.
    static const float speed = 3000.0f;

    auto machines = [](FSession& current){
        TArray<UWorld*> worlds{current.hostWorld()};
        for(int32 index = 0; index < current.guestCount; index++){
            worlds.Add(current.guestWorld(index));
        }
        return worlds;
    };
    auto shoot = [](FSession& current, float breakChance){
        FS_ProjectileSetup setup;
        setup.shooter = hostPawnOf(current, -1);
        setup.ammoItemId = TEXT("CoopTestArrow");
        setup.location = current.points.FindRef(TEXT("muzzle"));
        setup.direction = FVector(0.0f, 0.0f, -1.0f);
        setup.speed = speed;
        setup.gravity = 0.0f;
        setup.longestRange = 0.0f;   // D9 rule 3: an arrow has no range
        setup.maxFlightSeconds = 10.0f;
        setup.hitRadius = 2.0f;
        setup.breakChance = breakChance;
        return AAwakenProjectile::spawn(current.hostWorld(), setup);
    };

    start(this, session);
    once(this, session, TEXT("arrow item everywhere, cosmetic rules, a target block, watchers"), [watch, machines](FSession& current){
        registerArrowItem(current);
        ensureCosmeticRules(current.hostWorld());
        const APawn* hostPawn = hostPawnOf(current, -1);
        const FVector above = hostPawn != nullptr ? hostPawn->GetActorLocation() : FVector::ZeroVector;
        current.points.Add(TEXT("muzzle"), above + FVector(0.0f, 0.0f, 2000.0f));
        current.points.Add(TEXT("blockTop"), above + FVector(0.0f, 0.0f, 400.0f));
        spawnHostBlock(current, above + FVector(0.0f, 0.0f, 300.0f), FVector(2.0f, 2.0f, 2.0f), NAME_None);
        for(UWorld* world : machines(current)){
            watch->events.Add(recordCosmeticEvents(current, world));
            watch->projectiles.Add(recordSpawns(current, world, AAwakenProjectile::StaticClass()));
            watch->meshActors.Add(recordSpawns(current, world, AStaticMeshActor::StaticClass()));
            watch->looseItems.Add(recordSpawns(current, world, ALooseItemActor::StaticClass()));
        }
    });
    wait(this, session, 0.3);   // the block's body reaches the physics scene
    once(this, session, TEXT("host shoots an arrow that will break (breakChance 1)"), [this, shoot](FSession& current){
        AAwakenProjectile* arrow = shoot(current, 1.0f);
        if(!TestNotNull(TEXT("the host arrow spawned"), arrow)){
            current.failed = true;
            return;
        }
        TestFalse(TEXT("the host arrow does not replicate (D9 rule 1)"), arrow->GetIsReplicated());
        TestTrue(TEXT("the host arrow is hidden: the host draws a copy like everyone"), arrow->IsHidden());
    });
    step(this, session, TEXT("every machine gets the launch event and spawns a local copy"), [watch](FSession& current){
        for(int32 machine = 0; machine < watch->events.Num(); machine++){
            const bool hasLaunch = watch->events[machine]->ContainsByPredicate([](const FS_CosmeticEvent& event){
                return event.eventTag == T_Cosmetic_Event_Combat_ArrowLaunched;
            });
            // The host has its real arrow and its copy; a guest has only its copy.
            const int32 wantedProjectiles = machine == 0 ? 2 : 1;
            if(!hasLaunch || watch->projectiles[machine]->Num() < wantedProjectiles){
                return false;
            }
        }
        return true;
    }, replicateTimeout);
    once(this, session, TEXT("the launch event carries the host's path"), [this, watch](FSession& current){
        const FVector muzzle = current.points.FindRef(TEXT("muzzle"));
        for(int32 machine = 1; machine < watch->events.Num(); machine++){
            const FS_CosmeticEvent* launch = watch->events[machine]->FindByPredicate([](const FS_CosmeticEvent& event){
                return event.eventTag == T_Cosmetic_Event_Combat_ArrowLaunched;
            });
            TestTrue(TEXT("guest: start point (quantized)"), FVector(launch->location).Equals(muzzle, 2.0f));
            TestTrue(TEXT("guest: velocity"), FVector(launch->detailVector).Equals(FVector(0.0f, 0.0f, -speed), 2.0f));
            TestEqual(TEXT("guest: ammo id"), launch->detailId, FName(TEXT("CoopTestArrow")));
            TestEqual(TEXT("guest: exactly one copy"), watch->projectiles[machine]->Num(), 1);
            for(const TWeakObjectPtr<AActor>& copy : *watch->projectiles[machine]){
                if(copy.IsValid()){
                    TestFalse(TEXT("guest: the copy is local, not replicated"), copy->GetIsReplicated());
                }
            }
        }
    });
    step(this, session, TEXT("the arrow breaks: every machine gets the broken event and shows a local broken arrow"), [watch](FSession& current){
        const FVector blockTop = current.points.FindRef(TEXT("blockTop"));
        for(int32 machine = 0; machine < watch->events.Num(); machine++){
            const bool hasBroken = watch->events[machine]->ContainsByPredicate([&blockTop](const FS_CosmeticEvent& event){
                return event.eventTag == T_Cosmetic_Event_Combat_ArrowBroken && FVector(event.location).Equals(blockTop, 10.0f);
            });
            const bool hasMesh = watch->meshActors[machine]->ContainsByPredicate([&blockTop](const TWeakObjectPtr<AActor>& actor){
                return actor.IsValid() && actor->GetActorLocation().Equals(blockTop, 10.0f);
            });
            if(!hasBroken || !hasMesh){
                return false;
            }
        }
        return true;
    }, replicateTimeout);
    once(this, session, TEXT("the broken arrow is local and nothing was dropped"), [this, watch](FSession& current){
        const FVector blockTop = current.points.FindRef(TEXT("blockTop"));
        for(int32 machine = 0; machine < watch->meshActors.Num(); machine++){
            for(const TWeakObjectPtr<AActor>& actor : *watch->meshActors[machine]){
                if(actor.IsValid() && actor->GetActorLocation().Equals(blockTop, 10.0f)){
                    TestFalse(TEXT("broken arrow: not replicated (D9 rule 7)"), actor->GetIsReplicated());
                    TestTrue(TEXT("broken arrow: has a lifetime"), actor->GetLifeSpan() > 0.0f);
                }
            }
            TestEqual(TEXT("a broken arrow drops no loose arrow"), watch->looseItems[machine]->Num(), 0);
        }
        // D9 rule 1: a finished arrow goes back to the pool (hidden, no tick) instead of being destroyed.
        TestEqual(TEXT("the host's real arrow is finished after the hit"), watch->projectiles[0]->FilterByPredicate([](const TWeakObjectPtr<AActor>& actor){
            const AAwakenProjectile* projectile = Cast<AAwakenProjectile>(actor.Get());
            return projectile != nullptr && projectile->isInFlight();
        }).Num(), 0);
    });
    once(this, session, TEXT("host shoots an arrow that survives (breakChance 0)"), [shoot, watch, machines](FSession& current){
        int32 machine = 0;
        for(UWorld* world : machines(current)){
            const UProjectilePoolSubsystem* pool = UProjectilePoolSubsystem::get(world);
            watch->spawnedBeforeSecondShot.Add(watch->projectiles[machine]->Num());
            watch->pooledBeforeSecondShot.Add(pool != nullptr ? pool->countPooled(AAwakenProjectile::StaticClass()) : 0);
            machine++;
        }
        shoot(current, 0.0f);
    });
    step(this, session, TEXT("the surviving arrow drops one loose arrow on the host, and every guest receives it"), [watch](FSession& current){
        const FVector blockTop = current.points.FindRef(TEXT("blockTop"));
        for(int32 machine = 0; machine < watch->looseItems.Num(); machine++){
            const bool hasArrow = watch->looseItems[machine]->ContainsByPredicate([&blockTop](const TWeakObjectPtr<AActor>& actor){
                const ALooseItemActor* item = Cast<ALooseItemActor>(actor.Get());
                return item != nullptr && item->getEntry().itemId == FName(TEXT("CoopTestArrow")) && item->GetActorLocation().Equals(blockTop, 100.0f);
            });
            if(!hasArrow){
                return false;
            }
        }
        return true;
    }, replicateTimeout);
    once(this, session, TEXT("the loose arrow comes from the host"), [this, watch](FSession& current){
        for(int32 machine = 1; machine < watch->looseItems.Num(); machine++){
            for(const TWeakObjectPtr<AActor>& actor : *watch->looseItems[machine]){
                if(actor.IsValid()){
                    TestEqual(TEXT("guest: the loose arrow is the host's replicated actor (D9 rule 8)"), static_cast<int32>(actor->GetLocalRole()), static_cast<int32>(ROLE_SimulatedProxy));
                }
            }
        }
        // D9 rule 1: the second shot reuses what waits in each machine's pool. The host needs 2 (its arrow and its copy) and had both
        // back after the hit. A guest's first copy may still be flying (the test block is host-only, so the copy hits nothing).
        TestEqual(TEXT("host: still 2 projectiles spawned after the second shot (pooled)"), watch->projectiles[0]->Num(), 2);
        for(int32 machine = 0; machine < watch->projectiles.Num() && machine < watch->spawnedBeforeSecondShot.Num(); machine++){
            const int32 needed = machine == 0 ? 2 : 1;
            const int32 newSpawns = watch->projectiles[machine]->Num() - watch->spawnedBeforeSecondShot[machine];
            TestEqual(*FString::Printf(TEXT("machine %d: new spawns = what its pool could not give"), machine), newSpawns,
                FMath::Max(0, needed - watch->pooledBeforeSecondShot[machine]));
        }
        // Clean the loose arrow up with the session.
        for(const TWeakObjectPtr<AActor>& actor : *watch->looseItems[0]){
            current.spawned.Add(actor);
        }
    });
    finish(this, session);
    return true;
}


// ================================================================ FIX-10 (D6): one relevance owner on every machine

AWAKEN_COOP_TEST(FAwakenCoopRelevancePlayersTest, "Awaken.Coop.Relevance.Players")

bool FAwakenCoopRelevancePlayersTest::RunTest(const FString& parameters){
    const FSessionRef session = MakeShared<FSession>();
    start(this, session);
    step(this, session, TEXT("every machine registers every player body; the local body runs at full rate"), [this](FSession& current){
        const int32 players = current.guestCount + 1;
        TArray<UWorld*> worlds{current.hostWorld()};
        for(int32 index = 0; index < current.guestCount; index++){
            worlds.Add(current.guestWorld(index));
        }
        for(UWorld* world : worlds){
            if(actorsOf<AAwakenCharacter>(world).Num() < players){
                return false;   // a guest may not have every body yet
            }
        }
        for(UWorld* world : worlds){
            const FString who = world == current.hostWorld() ? TEXT("host") : TEXT("guest");
            URelevanceSubsystem* relevance = URelevanceSubsystem::get(world);
            if(!TestNotNull(*FString::Printf(TEXT("%s: URelevanceSubsystem (host and clients)"), *who), relevance)){
                continue;
            }
            relevance->updateTiers();
            for(AAwakenCharacter* body : actorsOf<AAwakenCharacter>(world)){
                TestTrue(*FString::Printf(TEXT("%s: %s registered"), *who, *body->GetName()), relevance->isRegistered(body));
                if(body->IsLocallyControlled()){
                    TestEqual(*FString::Printf(TEXT("%s: own body Near"), *who), relevance->getTier(body), E_SimulationTier::Near);
                    TestTrue(*FString::Printf(TEXT("%s: own body AlwaysTickPose (OPT-ANI-001)"), *who),
                        body->GetMesh()->VisibilityBasedAnimTickOption == EVisibilityBasedAnimTickOption::AlwaysTickPose);
                    TestEqual(*FString::Printf(TEXT("%s: own body every frame"), *who), body->GetMesh()->GetComponentTickInterval(), 0.0f);
                }else{
                    const FS_TierSettings& row = URelevanceSettings::getRow(URelevanceSettings::get()->playerTierSettings, relevance->getTier(body));
                    TestEqual(*FString::Printf(TEXT("%s: other body follows its row"), *who), body->GetMesh()->GetComponentTickInterval(), row.poseTickInterval);
                    TestTrue(*FString::Printf(TEXT("%s: other body's pose ticks"), *who), body->GetMesh()->IsComponentTickEnabled());
                }
            }
        }
        return true;
    }, 30.0);
    once(this, session, TEXT("the host moves its own body into the Medium band"), [](FSession& current){
        APawn* hostPawn = hostPawnOf(current, -1);
        const TMap<E_SimulationTier, FS_TierSettings>& rows = URelevanceSettings::get()->playerTierSettings;
        const float nearLimit = URelevanceSettings::getRow(rows, E_SimulationTier::Near).maxDistanceCm;
        const float mediumLimit = URelevanceSettings::getRow(rows, E_SimulationTier::Medium).maxDistanceCm;
        // Medium, and well inside the engine's 150 m net cull distance, so the guests keep the host's body.
        const float offset = (nearLimit + mediumLimit) * 0.5f + 1000.0f;
        if(hostPawn != nullptr){
            const FVector target = hostPawn->GetActorLocation() + FVector(offset, 0.0, 0.0);
            hostPawn->SetActorLocation(target, false, nullptr, ETeleportType::TeleportPhysics);
            current.points.Add(TEXT("hostBody"), hostPawn->GetActorLocation());
            current.numbers.Add(TEXT("hostId"), hostPawn->GetPlayerState() != nullptr ? hostPawn->GetPlayerState()->GetPlayerId() : -1);
        }
    });
    step(this, session, TEXT("guest 0 measures the host's body from its own view only"), [this](FSession& current){
        UWorld* guest = current.guestWorld(0);
        const AAwakenPlayerState* hostCopy = playerStateById(guest, static_cast<int32>(current.numbers.FindRef(TEXT("hostId"))));
        APawn* hostBody = hostCopy != nullptr ? hostCopy->GetPawn() : nullptr;
        const APlayerController* controller = localController(guest);
        const APawn* own = controller != nullptr ? controller->GetPawn() : nullptr;
        if(hostBody == nullptr || own == nullptr || !hostBody->GetActorLocation().Equals(current.points.FindRef(TEXT("hostBody")), 200.0f)){
            return false;   // the move has not arrived yet
        }
        URelevanceSubsystem* relevance = URelevanceSubsystem::get(guest);
        relevance->updateTiers();
        const TMap<E_SimulationTier, FS_TierSettings>& rows = URelevanceSettings::get()->playerTierSettings;
        const E_SimulationTier fromOwnView = URelevanceSettings::pickTierFromRows(rows, FVector::Dist(hostBody->GetActorLocation(), own->GetActorLocation()));
        TestEqual(TEXT("guest: the host's body tier comes from the guest's own body"), relevance->getTier(hostBody), fromOwnView);
        TestEqual(TEXT("guest: ... which is Medium (D6 rows)"), fromOwnView, E_SimulationTier::Medium);
        TestEqual(TEXT("guest: its pose runs at the Medium interval"), Cast<ACharacter>(hostBody)->GetMesh()->GetComponentTickInterval(),
            URelevanceSettings::getRow(rows, E_SimulationTier::Medium).poseTickInterval);
        return true;
    }, replicateTimeout);
    once(this, session, TEXT("the host measures a guest's body from every other player, never itself"), [this](FSession& current){
        UWorld* host = current.hostWorld();
        URelevanceSubsystem* relevance = URelevanceSubsystem::get(host);
        APawn* guestBody = hostPawnOf(current, 0);
        if(relevance == nullptr || guestBody == nullptr){
            TestTrue(TEXT("host: relevance and guest 0's body"), false);
            return;
        }
        relevance->updateTiers();
        float nearest = TNumericLimits<float>::Max();
        for(int32 index = -1; index < current.guestCount; index++){
            const APawn* other = hostPawnOf(current, index);
            if(other != nullptr && other != guestBody){
                nearest = FMath::Min(nearest, static_cast<float>(FVector::Dist(other->GetActorLocation(), guestBody->GetActorLocation())));
            }
        }
        TestEqual(TEXT("host: a guest's tier comes from the nearest other player (every player counts on the host)"), relevance->getTier(guestBody),
            URelevanceSettings::pickTierFromRows(URelevanceSettings::get()->playerTierSettings, nearest));
    });
    finish(this, session);
    return true;
}

#endif
