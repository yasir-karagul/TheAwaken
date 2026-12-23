// Game Flow guide, Dev Tools and Testing DT.4. Run: Automation RunTests Awaken.GameFlow
// Tests 1 to 3 are tier 1 (no world). Tests 4 and 5 are tier 2: they use a real game instance and a real world, as the Inventory and Equipment specs do.
// If the line traces of test 5 never hit, the fixture world has no physics scene; create it with FWorldInitializationValues().CreatePhysicsScene(true).
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "StructUtils/InstancedStruct.h"
#include "Components/BoxComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "GameFlowSaveSlotFramework/GameFlowSafeSpot.h"
#include "GameFlowSaveSlotFramework/GameFlowRestoreOrder.h"
#include "GameFlowSaveSlotFramework/GameFlowPositionSaveParticipant.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"
#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"
#include "GameFrameworkClassTable/AwakenGameState.h"
#include "ProgressionFramework/DA_StartingUnlocks.h"
#include "ProgressionFramework/ProgressionComponent.h"
#include "ProgressionFramework/01Structs/S_ProgressionFramework.h"
#include "SaveFramework/AwakenSaveGame.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "SaveFramework/SaveSubsystem.h"
#include "UObject/UnrealType.h"

namespace{
    FS_GameFlowSpotCandidate makeCandidate(double x, double y, int64 placementOrder){
        FS_GameFlowSpotCandidate candidate;
        candidate.location = FVector(x, y, 0.0);
        candidate.placementOrder = placementOrder;
        return candidate;
    }

    int32 indexOfKey(const TArray<FS_GameFlowRestoreStep>& order, const TCHAR* key){
        for(int32 index = 0; index < order.Num(); index++){
            if(order[index].saveKey == FName(key)){
                return index;
            }
        }
        return INDEX_NONE;
    }

    // A real game instance and an empty game world (the pattern of FInventoryTestFixture).
    class FGameFlowTestWorld{
    public:
        explicit FGameFlowTestWorld(FAutomationTestBase& test){
            // The same foreign startup error the Inventory fixture expects: the environment settings asset is not in a bare test run.
            const UAssetManager* manager = UAssetManager::GetIfInitialized();
            const FPrimaryAssetId environmentSettings(FPrimaryAssetType(TEXT("EnvironmentSettings")), FName(TEXT("DA_EnvironmentSettings_Default")));
            if(manager == nullptr || !manager->GetPrimaryAssetPath(environmentSettings).IsValid()){
                test.AddExpectedError(TEXT("DA_EnvironmentSettings_Default is missing"), EAutomationExpectedErrorFlags::Contains, 0);
            }
            gameInstance = NewObject<UGameInstance>(GEngine);
            gameInstance->AddToRoot();
            gameInstance->InitializeStandalone();   // a world context, an empty game world, and the game-instance subsystems
            testWorld = gameInstance->GetWorld();
            testWorld->InitializeActorsForPlay(FURL());
            testWorld->GetWorldSettings()->NotifyBeginPlay();   // actors spawned from here on begin play at once
        }

        ~FGameFlowTestWorld(){
            if(gameInstance != nullptr){
                gameInstance->Shutdown();
            }
            if(testWorld != nullptr){
                GEngine->DestroyWorldContext(testWorld);
                testWorld->DestroyWorld(false);
            }
            if(gameInstance != nullptr){
                gameInstance->RemoveFromRoot();
            }
        }

        UWorld* world() const{
            return testWorld;
        }

        // A solid box that blocks everything.
        AActor* addBox(const FVector& location, const FVector& extent) const{
            AActor* actor = testWorld->SpawnActor<AActor>(location, FRotator::ZeroRotator);
            UBoxComponent* box = NewObject<UBoxComponent>(actor);
            box->SetBoxExtent(extent);
            box->SetCollisionProfileName(TEXT("BlockAll"));
            actor->SetRootComponent(box);
            box->RegisterComponent();
            box->SetWorldLocation(location);
            return actor;
        }

    private:
        UGameInstance* gameInstance = nullptr;
        UWorld* testWorld = nullptr;
    };
}

// ---- Test 1 (tier 1): the nearest Save Point (R13 3.11, S1-F25) ---------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGameFlowNearestSavePointTest, "Awaken.GameFlow.NearestSavePoint", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGameFlowNearestSavePointTest::RunTest(const FString& parameters){
    const FVector origin = FVector::ZeroVector;

    TArray<FS_GameFlowSpotCandidate> none;
    TestEqual(TEXT("no Save Point: INDEX_NONE"), FGameFlowSafeSpot::pickNearest(none, origin), static_cast<int32>(INDEX_NONE));

    // The nearer one wins, whatever the order in the array.
    TArray<FS_GameFlowSpotCandidate> two;
    two.Add(makeCandidate(500.0, 0.0, 1));
    two.Add(makeCandidate(100.0, 0.0, 2));
    TestEqual(TEXT("the nearer one wins"), FGameFlowSafeSpot::pickNearest(two, origin), 1);

    // A tie: equal straight-line distance. The EARLIEST placed wins (lowest placementOrder), in either array order.
    TArray<FS_GameFlowSpotCandidate> tieA;
    tieA.Add(makeCandidate(100.0, 0.0, 7));
    tieA.Add(makeCandidate(-100.0, 0.0, 3));
    TestEqual(TEXT("tie: the earlier placed wins"), FGameFlowSafeSpot::pickNearest(tieA, origin), 1);
    TArray<FS_GameFlowSpotCandidate> tieB;
    tieB.Add(makeCandidate(-100.0, 0.0, 3));
    tieB.Add(makeCandidate(100.0, 0.0, 7));
    TestEqual(TEXT("tie: same answer with the array reversed"), FGameFlowSafeSpot::pickNearest(tieB, origin), 0);

    // The distance is measured from the SAVED position, not from the origin.
    TestEqual(TEXT("measured from the saved position"), FGameFlowSafeSpot::pickNearest(two, FVector(450.0, 0.0, 0.0)), 0);
    return true;
}

// ---- Test 2 (tier 1): the restore order and the load-order checker (Doc B06 3.6, B22 "B06 Load order") ----------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGameFlowRestoreOrderTest, "Awaken.GameFlow.RestoreOrder", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGameFlowRestoreOrderTest::RunTest(const FString& parameters){
    const TArray<FS_GameFlowRestoreStep>& world = FGameFlowRestoreOrder::world();
    const int32 difficulty = indexOfKey(world, TEXT("Difficulty"));
    const int32 time = indexOfKey(world, TEXT("Time"));
    const int32 weather = indexOfKey(world, TEXT("Weather"));
    const int32 containers = indexOfKey(world, TEXT("Inventory.World"));
    const int32 progression = indexOfKey(world, TEXT("Progression"));
    int32 bags = INDEX_NONE;
    for(int32 index = 0; index < world.Num(); index++){
        if(world[index].isWorldBags){
            bags = index;
        }
    }

    TestTrue(TEXT("every key with a built framework is in the table"), difficulty != INDEX_NONE && time != INDEX_NONE && weather != INDEX_NONE && containers != INDEX_NONE && progression != INDEX_NONE && bags != INDEX_NONE);
    TestTrue(TEXT("Difficulty before Time: nothing that reads difficulty runs first (step 2)"), difficulty < time);
    TestTrue(TEXT("Time before Weather (step 3 before 4): every later timer is against this clock"), time < weather);
    TestTrue(TEXT("Weather before containers"), weather < containers);
    TestTrue(TEXT("containers before the bags lying in the world (step 8 before 11)"), containers < bags);
    TestTrue(TEXT("the unlocked set last, before any player can use an unlock (step 12)"), bags < progression);

    // R04-R08-IG15: timed effects before stats; the Inventory row is the one skipped when the world bag won.
    const TArray<FS_GameFlowRestoreStep>& player = FGameFlowRestoreOrder::player();
    TestTrue(TEXT("the player table has rows"), player.Num() > 0);
    int32 skipRows = 0;
    for(const FS_GameFlowRestoreStep& step : player){
        if(step.skipWhenBagless){
            skipRows++;
            TestEqual(TEXT("only Inventory.Character is skipped when Bagless"), step.saveKey, FName(TEXT("Inventory.Character")));
        }
    }
    TestEqual(TEXT("exactly one row is skipped when Bagless"), skipRows, 1);

    // The load-order checker: world first, then each character, then the cover.
    FString problem;
    const TArray<FString> good = {TEXT("LoadStarted"), TEXT("SlotRead"), TEXT("W2"), TEXT("W2b skipped"), TEXT("W3"), TEXT("W12"), TEXT("WorldRestored"),
        TEXT("P1 Host"), TEXT("P2 File"), TEXT("P4 Host"), TEXT("P3 Saved"), TEXT("P5c"), TEXT("P6 Host"), TEXT("Gate:Loading.Gate.SaveRestored"),
        TEXT("LoadCompleted"), TEXT("CoverGone"), TEXT("ReadyForGameplay")};
    TestTrue(TEXT("a correct trace passes"), FGameFlowRestoreOrder::isLoadTraceInOrder(good, problem));

    const TArray<FString> worldLate = {TEXT("LoadStarted"), TEXT("W2"), TEXT("WorldRestored"), TEXT("W3"), TEXT("P1 Host"), TEXT("LoadCompleted")};
    TestFalse(TEXT("a World step after WorldRestored fails"), FGameFlowRestoreOrder::isLoadTraceInOrder(worldLate, problem));
    const TArray<FString> playerEarly = {TEXT("LoadStarted"), TEXT("W2"), TEXT("P1 Host"), TEXT("WorldRestored"), TEXT("LoadCompleted")};
    TestFalse(TEXT("a player restore before the world is restored fails"), FGameFlowRestoreOrder::isLoadTraceInOrder(playerEarly, problem));
    const TArray<FString> playerLate = {TEXT("LoadStarted"), TEXT("W2"), TEXT("WorldRestored"), TEXT("P1 Host"), TEXT("LoadCompleted"), TEXT("P5c")};
    TestFalse(TEXT("a player restore after LoadCompleted fails"), FGameFlowRestoreOrder::isLoadTraceInOrder(playerLate, problem));
    const TArray<FString> neverCompleted = {TEXT("LoadStarted"), TEXT("W2"), TEXT("WorldRestored"), TEXT("P1 Host")};
    TestFalse(TEXT("a trace with no LoadCompleted fails"), FGameFlowRestoreOrder::isLoadTraceInOrder(neverCompleted, problem));
    TestFalse(TEXT("the reason is written down"), problem.IsEmpty());

    // A new game has no World steps: only the setup entry.
    const TArray<FString> newGame = {TEXT("LoadStarted"), TEXT("NewWorldSetup"), TEXT("WorldRestored"), TEXT("P1 Host"), TEXT("P6 Host"), TEXT("LoadCompleted"), TEXT("CoverGone")};
    TestTrue(TEXT("a new-game trace passes"), FGameFlowRestoreOrder::isLoadTraceInOrder(newGame, problem));
    return true;
}

// ---- Test 3 (tier 1): the position participant refuses what it cannot read ------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGameFlowPositionRefusalTest, "Awaken.GameFlow.PositionRefusal", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGameFlowPositionRefusalTest::RunTest(const FString& parameters){
    UGameFlowPositionSaveParticipant* participant = NewObject<UGameFlowPositionSaveParticipant>(GetTransientPackage());
    FVector location = FVector::ZeroVector;
    float yaw = 0.0f;

    // A snapshot of another struct type: refused, and nothing is remembered.
    const FInstancedStruct wrongType = FInstancedStruct::Make(FS_GameFlowEmptyMessage());
    TestFalse(TEXT("a snapshot of the wrong type is refused"), participant->restoreFromSnapshot_Implementation(wrongType, 1));
    TestFalse(TEXT("and nothing is remembered"), participant->getRestoredPosition(location, yaw));

    // An empty snapshot: refused as well.
    const FInstancedStruct empty;
    TestFalse(TEXT("an empty snapshot is refused"), participant->restoreFromSnapshot_Implementation(empty, 1));
    TestFalse(TEXT("and nothing is remembered after it either"), participant->getRestoredPosition(location, yaw));

    // A good snapshot is kept, and clearRestoredPosition forgets it.
    FS_GameFlowPositionRecord record;
    record.location = FVector(10.0, 20.0, 30.0);
    record.yaw = 45.0f;
    const FInstancedStruct good = FInstancedStruct::Make(record);
    TestTrue(TEXT("a good snapshot is accepted"), participant->restoreFromSnapshot_Implementation(good, 1));
    TestTrue(TEXT("and remembered"), participant->getRestoredPosition(location, yaw));
    TestEqual(TEXT("location"), location, record.location);
    TestEqual(TEXT("yaw"), yaw, record.yaw);
    participant->clearRestoredPosition();
    TestFalse(TEXT("clearRestoredPosition forgets it"), participant->getRestoredPosition(location, yaw));
    return true;
}

// ---- Test 4 (tier 2): the position survives a save and a restore on a real PlayerState and pawn ---------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGameFlowPositionRoundTripTest, "Awaken.GameFlow.PositionRoundTrip", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGameFlowPositionRoundTripTest::RunTest(const FString& parameters){
    FGameFlowTestWorld fixture(*this);
    UWorld* world = fixture.world();

    APlayerState* playerState = world->SpawnActor<APlayerState>();
    ACharacter* character = world->SpawnActor<ACharacter>(FVector(123.0, 456.0, 789.0), FRotator(0.0f, 90.0f, 0.0f));
    TestNotNull(TEXT("the PlayerState and the character exist"), playerState);
    TestNotNull(TEXT("the character exists"), character);
    if(playerState == nullptr || character == nullptr){
        return false;
    }
    character->SetPlayerState(playerState);   // also tells the PlayerState which pawn is its own

    UGameFlowPositionSaveParticipant* participant = NewObject<UGameFlowPositionSaveParticipant>(playerState);
    TestEqual(TEXT("the key"), participant->saveKey, FName(TEXT("Position.Character")));
    TestTrue(TEXT("the scope is Character"), participant->scope == E_SaveScope::Character);

    FInstancedStruct snapshot;
    TestTrue(TEXT("a player with a pawn writes a record"), participant->getSnapshotForSave_Implementation(snapshot));
    const FS_GameFlowPositionRecord* record = snapshot.GetPtr<FS_GameFlowPositionRecord>();
    TestNotNull(TEXT("the record has the right type"), record);
    if(record != nullptr){
        TestTrue(TEXT("the record holds the pawn's location"), record->location.Equals(character->GetActorLocation(), 0.5));
        TestEqual(TEXT("the record holds the pawn's yaw"), record->yaw, 90.0f, 0.5f);
    }

    // The pawn is gone (a new session): a fresh participant restores the position from the snapshot.
    UGameFlowPositionSaveParticipant* fresh = NewObject<UGameFlowPositionSaveParticipant>(playerState);
    TestTrue(TEXT("the snapshot is accepted"), fresh->restoreFromSnapshot_Implementation(snapshot, 1));
    FVector restoredLocation = FVector::ZeroVector;
    float restoredYaw = 0.0f;
    TestTrue(TEXT("the position is remembered"), fresh->getRestoredPosition(restoredLocation, restoredYaw));
    TestTrue(TEXT("the same location"), restoredLocation.Equals(character->GetActorLocation(), 0.5));
    TestEqual(TEXT("the same yaw"), restoredYaw, 90.0f, 0.5f);

    // A player with no pawn (Downed, away, not spawned) writes nothing, so Save keeps the previous record.
    APlayerState* noPawn = world->SpawnActor<APlayerState>();
    UGameFlowPositionSaveParticipant* idle = NewObject<UGameFlowPositionSaveParticipant>(noPawn);
    FInstancedStruct unused;
    TestFalse(TEXT("a player with no pawn writes no record"), idle->getSnapshotForSave_Implementation(unused));
    return true;
}

// ---- Test 5 (tier 2): the safe-position rule against a real world --------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGameFlowSafeSpotWorldTest, "Awaken.GameFlow.SafeSpotWorld", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGameFlowSafeSpotWorldTest::RunTest(const FString& parameters){
    FGameFlowTestWorld fixture(*this);
    UWorld* world = fixture.world();

    fixture.addBox(FVector(0.0, 0.0, -50.0), FVector(2000.0, 2000.0, 50.0));   // a floor, its top at z = 0
    fixture.addBox(FVector(500.0, 0.0, 0.0), FVector(60.0, 60.0, 300.0));   // a tall solid block: a piece or a rock on the spot

    FVector spot = FVector::ZeroVector;
    TestTrue(TEXT("free ground is usable"), FGameFlowSafeSpot::isUsable(world, FVector(0.0, 0.0, 50.0), spot));
    TestTrue(TEXT("the spot rests on the floor, not inside it"), spot.Z > 80.0 && spot.Z < 110.0);
    TestFalse(TEXT("no ground is not usable"), FGameFlowSafeSpot::isUsable(world, FVector(9000.0, 9000.0, 50.0), spot));
    TestFalse(TEXT("a spot inside a solid block is not usable"), FGameFlowSafeSpot::isUsable(world, FVector(500.0, 0.0, 50.0), spot));

    // Decision D9: a pawn standing on the spot does not make it unusable (another player, an idle NPC).
    ACharacter* bystander = world->SpawnActor<ACharacter>(FVector(0.0, 0.0, 100.0), FRotator::ZeroRotator);
    TestNotNull(TEXT("a character stands on the spot"), bystander);
    TestTrue(TEXT("a pawn on the spot does not block it"), FGameFlowSafeSpot::isUsable(world, FVector(0.0, 0.0, 50.0), spot));

    // The ladder.
    const FVector freeSpot(0.0, 0.0, 50.0);
    const FVector blockedSpot(500.0, 0.0, 50.0);
    const FVector gameStart(200.0, 0.0, 50.0);
    FS_GameFlowSpotResult result = FGameFlowSafeSpot::resolve(world, true, freeSpot, gameStart);
    TestTrue(TEXT("a usable saved spot is used"), result.found && result.rung == E_GameFlowSpotRung::Saved);
    result = FGameFlowSafeSpot::resolve(world, true, blockedSpot, gameStart);
    TestTrue(TEXT("a blocked saved spot falls back to the game start (no Save Point in this world)"), result.found && result.rung == E_GameFlowSpotRung::GameStart);
    result = FGameFlowSafeSpot::resolve(world, false, blockedSpot, gameStart);
    TestTrue(TEXT("a new character starts at the game start"), result.found && result.rung == E_GameFlowSpotRung::GameStart);
    result = FGameFlowSafeSpot::resolve(world, true, FVector(9000.0, 9000.0, 50.0), FVector(9500.0, 9500.0, 50.0));
    TestFalse(TEXT("nothing usable anywhere is reported"), result.found);
    TestTrue(TEXT("and the rung says so"), result.rung == E_GameFlowSpotRung::Unusable);
    TestTrue(TEXT("the caller still gets the game start"), result.location.Equals(FVector(9500.0, 9500.0, 50.0), 0.5));

    // A blocked game start: the nearest usable spot in the rings around it.
    FVector found = FVector::ZeroVector;
    TestTrue(TEXT("a free spot is found around a blocked centre"), FGameFlowSafeSpot::findUsableAround(world, FVector(500.0, 0.0, 0.0), found));
    TestTrue(TEXT("and it is outside the block"), FMath::Abs(found.X - 500.0) > 60.0 || FMath::Abs(found.Y) > 60.0);
    return true;
}

// ---- Test 6 (tier 2): a World file with no Progression record is seeded (R06 guide 8.1 and 8.4) ---------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGameFlowMissingProgressionRecordTest, "Awaken.GameFlow.MissingProgressionRecord", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FGameFlowMissingProgressionRecordTest::RunTest(const FString& parameters){
    const FGameplayTag sawmill = FGameplayTag::RequestGameplayTag(FName(TEXT("Progression.Blueprint.Building.Sawmill")), false);
    const FGameplayTag stoneWall = FGameplayTag::RequestGameplayTag(FName(TEXT("Progression.Blueprint.Building.StoneWall")), false);
    if(!sawmill.IsValid() || !stoneWall.IsValid()){
        AddWarning(TEXT("Skipped: the content tags Progression.Blueprint.Building.Sawmill and StoneWall are needed."));
        return true;
    }

    // Setup data other frameworks still miss in this project. It is logged when the game instance and the GameState start and has nothing to do with
    // this test. -1 = ignored when it comes, not required.
    const TCHAR* foreignErrors[] = {TEXT("Difficulty data check failed"), TEXT("Survival Tick framework"), TEXT("no meter data"), TEXT("DA_UIConfig"), TEXT("DA_SettingsConfig")};
    for(const TCHAR* foreignError : foreignErrors){
        AddExpectedError(foreignError, EAutomationExpectedErrorFlags::Contains, -1, false);
    }

    // One loaded world: a fresh GameState whose starting set is Sawmill, and a World file with or without a Progression record.
    auto runCase = [&](bool fileHasRecord){
        const FString label = fileHasRecord ? TEXT("with a record: ") : TEXT("without a record: ");
        FGameFlowTestWorld fixture(*this);
        UGameInstance* gameInstance = fixture.world()->GetGameInstance();
        UGameFlowSubsystem* gameFlow = gameInstance->GetSubsystem<UGameFlowSubsystem>();
        USaveSubsystem* save = gameInstance->GetSubsystem<USaveSubsystem>();
        fixture.world()->SpawnActor<AAwakenGameState>();
        UProgressionComponent* progression = UProgressionComponent::findProgression(gameInstance);
        FObjectPropertyBase* loadedWorld = FindFProperty<FObjectPropertyBase>(USaveSubsystem::StaticClass(), TEXT("loadedWorld"));
        FObjectPropertyBase* startingUnlocks = FindFProperty<FObjectPropertyBase>(UProgressionComponent::StaticClass(), TEXT("loadedStartingUnlocks"));
        if(!TestTrue(label + TEXT("the test world is complete"), gameFlow != nullptr && save != nullptr && progression != nullptr && loadedWorld != nullptr && startingUnlocks != nullptr)){
            return;
        }

        UDA_StartingUnlocks* startingSet = NewObject<UDA_StartingUnlocks>(progression);
        startingSet->startingTags.AddTag(sawmill);
        startingUnlocks->SetObjectPropertyValue_InContainer(progression, startingSet);

        UAwakenWorldSave* file = NewObject<UAwakenWorldSave>(save);
        if(fileHasRecord){
            FS_ProgressionSaveRecord record;
            record.unlockedTags.Add(stoneWall.GetTagName());
            file->setSnapshot(TEXT("Progression"), 1, FInstancedStruct::Make(record));
        }
        loadedWorld->SetObjectPropertyValue_InContainer(save, file);

        TestFalse(label + TEXT("not ready before the restore"), progression->isReady());
        TestTrue(label + TEXT("the World restore succeeds"), gameFlow->runWorldRestoreSteps());
        TestTrue(label + TEXT("the unlocked set is ready after the restore"), progression->isReady());
        TestTrue(label + TEXT("the starting set is unlocked"), progression->isUnlocked(sawmill));
        TestEqual(label + TEXT("StoneWall is unlocked only when the file says so"), progression->isUnlocked(stoneWall), fileHasRecord);
        if(!fileHasRecord){
            TestTrue(label + TEXT("a grant is accepted"), progression->grantUnlock(stoneWall).success);
        }
        TestEqual(label + TEXT("the set holds exactly the two tags"), progression->getAllUnlocked().Num(), 2);
        // The participant refuses to write an unseeded set, so the next save would have no record either.
        FInstancedStruct snapshot;
        const AAwakenGameState* gameState = fixture.world()->GetGameState<AAwakenGameState>();
        USaveParticipantComponent* participant = nullptr;
        for(UActorComponent* component : gameState->GetComponents()){
            USaveParticipantComponent* candidate = Cast<USaveParticipantComponent>(component);
            if(candidate != nullptr && IBPI_SaveParticipant::Execute_getSaveKey(candidate) == FName(TEXT("Progression"))){
                participant = candidate;
            }
        }
        TestTrue(label + TEXT("the next save writes a Progression record"), participant != nullptr && IBPI_SaveParticipant::Execute_getSnapshotForSave(participant, snapshot));
    };
    runCase(false);
    runCase(true);
    return true;
}

#endif
