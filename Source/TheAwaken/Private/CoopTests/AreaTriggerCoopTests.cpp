// Private/CoopTests/AreaTriggerCoopTests.cpp
// Doc B15 guide, "Testing and troubleshooting": the play checks of the list, on the real /Game/Awaken/Tests/TestMap_AreaTrigger with the real
// DT_StoryChain. The editor checks (Data Validation, copy and paste) are in AreaTriggerVolumeFramework/Tests.
//
//   Awaken.Coop.AreaTrigger.Volumes     host and one guest: Discovery, Part 1 and a guest, Part 2 before and after Part 1, the day gate and a
//                                       night's sleep (Step 13), a volume that streams in, the guest window
//   Awaken.Coop.AreaTrigger.LateGuest   a PlayerStart inside a volume (host and a guest who joins later), the host on Part 1, Downed and Healthy
//   Awaken.Coop.AreaTrigger.SaveLoad    Play Standalone: a Story volume fires for the one player; save, then load the slot
//
// Not covered: Peaceful (no Difficulty profile exists in Content yet) and a save made at a Save Point actor (nothing to aim at yet, B18 report 7).
// The save goes through the same request a Save Point makes.
#include "CoopTests/CoopTestHarness.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AreaTriggerVolumeFramework/AreaTriggerVolume.h"
#include "CheckpointRespawnFramework/00Enums/E_CheckpointRespawnFramework.h"
#include "Engine/GameInstance.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"
#include "GameFlowSaveSlotFramework/AwakenGameFlowSettings.h"
#include "GameFlowSaveSlotFramework/AwakenMainMenuGameMode.h"
#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFrameworkClassTable/AwakenGameMode.h"
#include "GameFrameworkClassTable/AwakenPlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Misc/OutputDevice.h"
#include "Misc/OutputDeviceRedirector.h"
#include "ProgressionFramework/DA_StartingUnlocks.h"
#include "ProgressionFramework/ProgressionComponent.h"
#include "SaveFramework/SaveSubsystem.h"
#include "TimeFramework/TimeSubsystem.h"

// Everything sits inside this namespace, so a unity build never mixes these helpers with another test file's.
namespace AwakenAreaTriggerCoop{
    using namespace AwakenCoop;

    const TCHAR* const testMap = TEXT("/Game/Awaken/Tests/TestMap_AreaTrigger");
    const TCHAR* const testSlot = TEXT("AutoTest_AreaTrigger");

    const TCHAR* const stoneWall = TEXT("Progression.Blueprint.Building.StoneWall");   // the volume around the PlayerStart
    const TCHAR* const testCave = TEXT("Progression.Discovery.Location.TestCave");
    const TCHAR* const stoneSpear = TEXT("Progression.Recipe.StoneSpear");             // the streamed volume
    const TCHAR* const climbing = TEXT("Progression.Ability.Climbing");                // the same volume, for the late guest
    const TCHAR* const part1 = TEXT("Progression.Story.Part1");
    const TCHAR* const part2 = TEXT("Progression.Story.Part2");
    const TCHAR* const part3 = TEXT("Progression.Story.Part3");
    const TCHAR* const storyComplete = TEXT("Progression.Story.Complete");

    // The pads of the map (editor work of Step 11).
    const FVector caveCenter(-1200.0, 0.0, 0.0);
    const FVector part1Center(1200.0, -900.0, 0.0);
    const FVector part2Center(1200.0, 0.0, 0.0);
    const FVector part3Center(1200.0, 900.0, 0.0);
    const FVector streamedCenter(-1200.0, 1400.0, 0.0);
    const FVector nowhere(0.0, 1400.0, 0.0);

    constexpr double arriveTimeout = 10.0;
    constexpr double grantTimeout = 5.0;

    // What LogAwakenTrigger wrote, at Verbose ("Raise the log first").
    class FTriggerLog : public FOutputDevice{
    public:
        virtual void Serialize(const TCHAR* text, ELogVerbosity::Type verbosity, const FName& category) override{
            static const FName wanted(TEXT("LogAwakenTrigger"));
            if(category == wanted){
                FScopeLock lock(&guard);
                lines.Add(TPair<ELogVerbosity::Type, FString>(verbosity, FString(text)));
            }
        }
        virtual bool CanBeUsedOnMultipleThreads() const override{
            return true;
        }
        int32 count(const FString& part) const{
            FScopeLock lock(&guard);
            int32 found = 0;
            for(const TPair<ELogVerbosity::Type, FString>& line : lines){
                found += line.Value.Contains(part) ? 1 : 0;
            }
            return found;
        }
        int32 countGranted(const TCHAR* tagName) const{
            return count(FString::Printf(TEXT("granted '%s'"), tagName));
        }
        // Warnings and errors: a refusal is normal play, so there must be none.
        int32 countProblems() const{
            FScopeLock lock(&guard);
            int32 found = 0;
            for(const TPair<ELogVerbosity::Type, FString>& line : lines){
                found += line.Key <= ELogVerbosity::Warning ? 1 : 0;
            }
            return found;
        }
        void clear(){
            FScopeLock lock(&guard);
            lines.Reset();
        }
    private:
        mutable FCriticalSection guard;
        TArray<TPair<ELogVerbosity::Type, FString>> lines;
    };
    using FTriggerLogRef = TSharedRef<FTriggerLog>;

    FTriggerLogRef watchLog(const FSessionRef& session){
        FTriggerLogRef log = MakeShared<FTriggerLog>();
        const ELogVerbosity::Type previous = LogAwakenTrigger.GetVerbosity();
        LogAwakenTrigger.SetVerbosity(ELogVerbosity::Verbose);
        GLog->AddOutputDevice(&log.Get());
        session->cleanups.Add([log, previous](){
            GLog->RemoveOutputDevice(&log.Get());
            LogAwakenTrigger.SetVerbosity(previous);
        });
        return log;
    }

    FGameplayTag tagOf(const TCHAR* tagName){
        return FGameplayTag::RequestGameplayTag(FName(tagName), false);
    }

    bool isUnlockedIn(UWorld* world, const TCHAR* tagName){
        const UProgressionComponent* progression = UProgressionComponent::findProgression(world);
        const FGameplayTag tag = tagOf(tagName);
        return progression != nullptr && tag.IsValid() && progression->isUnlocked(tag);
    }

    AAreaTriggerVolume* volumeFor(UWorld* world, const TCHAR* tagName){
        const FGameplayTag tag = tagOf(tagName);
        for(AAreaTriggerVolume* volume : actorsOf<AAreaTriggerVolume>(world)){
            if(volume->unlockTag == tag){
                return volume;
            }
        }
        return nullptr;
    }

    void runCommand(UWorld* world, const TCHAR* command){
        IConsoleManager::Get().ProcessUserConsoleInput(command, *GLog, world);
    }

    // The player's pawn on their own machine. -1 = the host.
    APawn* ownPawn(FSession& session, int32 index){
        const APlayerController* controller = localController(index < 0 ? session.hostWorld() : session.guestWorld(index));
        return controller != nullptr ? controller->GetPawn() : nullptr;
    }

    AAwakenPlayerState* hostStateOf(FSession& session, int32 index){
        const APawn* pawn = hostPawnOf(session, index);
        return pawn != nullptr ? pawn->GetPlayerState<AAwakenPlayerState>() : nullptr;
    }

    FString who(int32 index){
        return index < 0 ? FString(TEXT("the host")) : FString::Printf(TEXT("guest %d"), index);
    }

    // The host puts the player on a spot, and the step waits until both machines agree.
    void putAt(FAutomationTestBase* test, const FSessionRef& session, int32 index, const FVector& spot, const FString& place){
        once(test, session, FString::Printf(TEXT("%s is put %s"), *who(index), *place), [index, spot](FSession& current){
            if(APawn* pawn = hostPawnOf(current, index)){
                pawn->TeleportTo(FVector(spot.X, spot.Y, pawn->GetActorLocation().Z + 2.0), FRotator::ZeroRotator, false, true);
            }
        });
        step(test, session, FString::Printf(TEXT("%s stands %s"), *who(index), *place), [index, spot](FSession& current){
            const APawn* onHost = hostPawnOf(current, index);
            const APawn* own = ownPawn(current, index);
            return onHost != nullptr && own != nullptr && FVector::Dist2D(onHost->GetActorLocation(), spot) < 60.0 && FVector::Dist2D(own->GetActorLocation(), spot) < 60.0;
        }, arriveTimeout);
    }

    // The player walks with their own movement input on their own machine, as in play: a guest's steps reach the host through the character movement.
    void walkTo(FAutomationTestBase* test, const FSessionRef& session, int32 index, const FVector& spot, const FString& place){
        step(test, session, FString::Printf(TEXT("%s walks %s"), *who(index), *place), [index, spot](FSession& current){
            APawn* pawn = ownPawn(current, index);
            if(pawn == nullptr){
                return false;
            }
            const FVector offset = (spot - pawn->GetActorLocation()) * FVector(1.0, 1.0, 0.0);
            if(offset.Size() < 60.0){
                return true;
            }
            pawn->AddMovementInput(offset.GetSafeNormal(), 1.0f, true);
            return false;
        }, 20.0);
    }

    void waitForUnlock(FAutomationTestBase* test, const FSessionRef& session, const TCHAR* tagName, const FString& label, double timeout = grantTimeout){
        step(test, session, label, [tagName](FSession& current){
            return isUnlockedIn(current.hostWorld(), tagName);
        }, timeout);
    }

    void staysLocked(FAutomationTestBase* test, const FSessionRef& session, const TCHAR* tagName, const FString& label){
        hold(test, session, label, [tagName](FSession& current){
            return !isUnlockedIn(current.hostWorld(), tagName);
        }, 1.0);
    }

    void rememberSpot(FSession& session, int32 index){
        if(const APawn* pawn = hostPawnOf(session, index)){
            session.points.Add(TEXT("spot"), pawn->GetActorLocation());
        }
    }

    double movedSince(FSession& session, int32 index){
        const APawn* pawn = hostPawnOf(session, index);
        return pawn != nullptr ? FVector::Dist2D(pawn->GetActorLocation(), session.points.FindRef(TEXT("spot"))) : MAX_dbl;
    }

    // ---------------------------------------------------------------- Awaken.Coop.AreaTrigger.Volumes

    AWAKEN_COOP_TEST(FAreaTriggerVolumesCoopTest, "Awaken.Coop.AreaTrigger.Volumes")
    bool FAreaTriggerVolumesCoopTest::RunTest(const FString&){
        FSessionRef session = MakeShared<FSession>();
        session->guestCount = 1;
        session->mapName = testMap;
        const FTriggerLogRef log = watchLog(session);
        start(this, session);

        once(this, session, TEXT("the guest window has no volume, and Awaken.Trigger.List says so"), [this, log](FSession& current){
            TestEqual(TEXT("volumes on the host"), actorsOf<AAreaTriggerVolume>(current.hostWorld()).Num(), 5);
            TestEqual(TEXT("volumes on the guest"), actorsOf<AAreaTriggerVolume>(current.guestWorld(0)).Num(), 0);
            log->clear();
            runCommand(current.guestWorld(0), TEXT("Awaken.Trigger.List"));
            TestEqual(TEXT("the guest's list is ignored"), log->count(TEXT("[Client] Awaken.Trigger.List ignored")), 1);
            log->clear();
            runCommand(current.hostWorld(), TEXT("Awaken.Trigger.List"));
            TestEqual(TEXT("the host's list has five volumes"), log->count(TEXT("5 area trigger volume(s).")), 1);
            TestEqual(TEXT("four are open"), log->count(TEXT("'  open")), 4);
            TestEqual(TEXT("the one at the PlayerStart is spent"), log->count(FString::Printf(TEXT("'%s'  spent"), stoneWall)), 1);
            log->clear();
        });

        // Discovery: the guest walks in.
        putAt(this, session, 0, caveCenter + FVector(450.0, 0.0, 0.0), TEXT("outside the cave volume"));
        staysLocked(this, session, testCave, TEXT("nothing happens outside the cave volume"));
        walkTo(this, session, 0, caveCenter, TEXT("into the cave volume"));
        waitForUnlock(this, session, testCave, TEXT("the guest unlocked the cave"));
        step(this, session, TEXT("the guest's own unlocked set has it too"), [](FSession& current){
            return isUnlockedIn(current.guestWorld(0), testCave);
        }, grantTimeout);
        putAt(this, session, -1, caveCenter + FVector(100.0, 0.0, 0.0), TEXT("in the spent cave volume"));
        wait(this, session, 0.5);
        once(this, session, TEXT("the host gets nothing from the spent volume"), [this, log](FSession& current){
            TestEqual(TEXT("the cave was granted once"), log->countGranted(testCave), 1);
            TestEqual(TEXT("no refusal either"), log->count(TEXT("was refused")), 0);
            const AAreaTriggerVolume* cave = volumeFor(current.hostWorld(), testCave);
            TestTrue(TEXT("the cave volume is spent"), cave != nullptr && cave->isSpent());
        });

        // Part 1: a guest does not count.
        once(this, session, TEXT("clear the log"), [log](FSession&){
            log->clear();
        });
        putAt(this, session, 0, part1Center, TEXT("in the Part 1 volume"));
        staysLocked(this, session, part1, TEXT("a guest does not advance the story"));
        once(this, session, TEXT("one line says that only the host counts"), [this, log](FSession&){
            TestEqual(TEXT("lines about the guest"), log->count(TEXT("a Story volume counts only the host")), 1);
            log->clear();
        });

        // Part 2 before Part 1.
        putAt(this, session, -1, part2Center, TEXT("in the Part 2 volume, before Part 1"));
        staysLocked(this, session, part2, TEXT("Part 2 waits for Part 1"));
        once(this, session, TEXT("the wait is normal play, not a warning"), [this, log](FSession& current){
            TestEqual(TEXT("one line says what is missing"), log->count(TEXT("'Progression.Story.Part1' is not unlocked yet, so 'Progression.Story.Part2' waits.")), 1);
            TestEqual(TEXT("warnings and errors"), log->countProblems(), 0);
            rememberSpot(current, -1);
            runCommand(current.hostWorld(), TEXT("Awaken.Unlock.Grant Progression.Story.Part1"));
        });
        waitForUnlock(this, session, part2, TEXT("Part 1 arrives and Part 2 is granted"), 1.0);
        once(this, session, TEXT("without moving"), [this, log](FSession& current){
            TestTrue(TEXT("the host stood still"), movedSince(current, -1) < 1.0);
            TestEqual(TEXT("the Part 2 volume granted it"), log->countGranted(part2), 1);
            TestEqual(TEXT("the guest in the Part 1 volume granted nothing"), log->countGranted(part1), 0);
            log->clear();
        });
        // Part 2's message also makes the waiting Part 3 volume look once, on the next frame. Let that pass before the host goes there.
        wait(this, session, 0.3);

        // Step 13: Part 3 has minimumDays 1 in DT_StoryChain. The host sleeps inside the volume.
        putAt(this, session, -1, part3Center, TEXT("in the Part 3 volume, on day 0"));
        staysLocked(this, session, part3, TEXT("Part 3 is too early"));
        once(this, session, TEXT("the refusal says TooEarly; then it is evening"), [this, log](FSession& current){
            const UTimeSubsystem* time = UTimeSubsystem::get(current.hostWorld());
            TestEqual(TEXT("days passed"), time != nullptr ? time->getDaysPassed() : -1, static_cast<int64>(0));
            TestEqual(TEXT("refused once"), log->count(TEXT("was refused 'Progression.Story.Part3': Progression.FailReason.TooEarly")), 1);
            rememberSpot(current, -1);
            runCommand(current.hostWorld(), TEXT("Awaken.Time.Set 21:30"));
        });
        staysLocked(this, session, part3, TEXT("still day 0 in the evening"));
        once(this, session, TEXT("everyone goes to sleep where they stand"), [](FSession& current){
            runCommand(current.hostWorld(), TEXT("Awaken.Time.SimulateRegister 0"));
            runCommand(current.hostWorld(), TEXT("Awaken.Time.SimulateRegister 1"));
        });
        waitForUnlock(this, session, part3, TEXT("the group wakes on the new day and Part 3 is granted"), 15.0);
        once(this, session, TEXT("without leaving, and the story is complete"), [this, log](FSession& current){
            const UTimeSubsystem* time = UTimeSubsystem::get(current.hostWorld());
            TestEqual(TEXT("days passed"), time != nullptr ? time->getDaysPassed() : -1, static_cast<int64>(1));
            TestTrue(TEXT("the host stood still"), movedSince(current, -1) < 1.0);
            TestEqual(TEXT("granted once"), log->countGranted(part3), 1);
            TestTrue(TEXT("Progression.Story.Complete"), isUnlockedIn(current.hostWorld(), storyComplete));
            log->clear();
        });

        // A volume streams in around a guest who stands still: a Level Streaming Volume on the pad loads the level that holds it.
        once(this, session, TEXT("the streamed volume is not loaded yet"), [this](FSession& current){
            TestNull(TEXT("on the host"), volumeFor(current.hostWorld(), stoneSpear));
            TestFalse(TEXT("unlocked"), isUnlockedIn(current.hostWorld(), stoneSpear));
        });
        putAt(this, session, 0, streamedCenter, TEXT("where a volume will stream in"));
        once(this, session, TEXT("the guest stands still"), [](FSession& current){
            rememberSpot(current, 0);
        });
        waitForUnlock(this, session, stoneSpear, TEXT("the streamed volume finds the guest inside it"), 15.0);
        wait(this, session, 1.0);
        once(this, session, TEXT("without moving, once, and only on the host"), [this, log](FSession& current){
            TestTrue(TEXT("the guest stood still"), movedSince(current, 0) < 1.0);
            TestEqual(TEXT("granted once"), log->countGranted(stoneSpear), 1);
            TestEqual(TEXT("volumes on the host"), actorsOf<AAreaTriggerVolume>(current.hostWorld()).Num(), 6);
            TestEqual(TEXT("volumes on the guest"), actorsOf<AAreaTriggerVolume>(current.guestWorld(0)).Num(), 0);
            TestEqual(TEXT("warnings and errors"), log->countProblems(), 0);
        });
        finish(this, session);
        return true;
    }

    // ---------------------------------------------------------------- Awaken.Coop.AreaTrigger.LateGuest

    AWAKEN_COOP_TEST(FAreaTriggerLateGuestCoopTest, "Awaken.Coop.AreaTrigger.LateGuest")
    bool FAreaTriggerLateGuestCoopTest::RunTest(const FString&){
        FSessionRef session = MakeShared<FSession>();
        session->guestCount = 0;
        session->mapName = testMap;
        const FTriggerLogRef log = watchLog(session);
        start(this, session);

        // A PlayerStart inside a volume: the host.
        once(this, session, TEXT("the host started inside a volume and it fired"), [this, log](FSession& current){
            const UDA_StartingUnlocks* starting = LoadObject<UDA_StartingUnlocks>(nullptr, TEXT("/Game/Progression/Data/DA_StartingUnlocks.DA_StartingUnlocks"));
            TestTrue(TEXT("StoneWall is not one of the starting unlocks"), starting != nullptr && !starting->startingTags.HasTagExact(tagOf(stoneWall)));
            TestTrue(TEXT("StoneWall is unlocked"), isUnlockedIn(current.hostWorld(), stoneWall));
            TestEqual(TEXT("granted once, by the volume"), log->countGranted(stoneWall), 1);
        });

        // The host on Part 1, on foot.
        putAt(this, session, -1, part1Center - FVector(450.0, 0.0, 0.0), TEXT("outside the Part 1 volume"));
        staysLocked(this, session, part1, TEXT("nothing happens outside the Part 1 volume"));
        walkTo(this, session, -1, part1Center, TEXT("into the Part 1 volume"));
        waitForUnlock(this, session, part1, TEXT("the host advanced the story"));

        // A PlayerStart inside a volume: a guest who joins a running world. The volume there is spent, so it gets another tag to grant. It began play
        // long before the guest exists, so only the check of Step 9 can find them.
        once(this, session, TEXT("the volume at the PlayerStart gets a fresh tag"), [this, log](FSession& current){
            TestEqual(TEXT("Part 1 was granted once, by the volume"), log->countGranted(part1), 1);
            AAreaTriggerVolume* volume = volumeFor(current.hostWorld(), stoneWall);
            if(TestNotNull(TEXT("the volume at the PlayerStart"), volume)){
                volume->unlockTag = tagOf(climbing);
                TestFalse(TEXT("it is open again"), volume->isSpent());
            }
        });
        staysLocked(this, session, climbing, TEXT("nobody is inside it"));
        joinLate(this, session);
        waitForUnlock(this, session, climbing, TEXT("the guest who joined inside it was found"));
        once(this, session, TEXT("once"), [this, log](FSession& current){
            TestEqual(TEXT("granted once"), log->countGranted(climbing), 1);
            TestTrue(TEXT("the guest is still at the PlayerStart"), hostPawnOf(current, 0) != nullptr && hostPawnOf(current, 0)->GetActorLocation().Size2D() < 200.0);
            log->clear();
        });

        // Downed inside a volume, then Healthy (Step 10).
        once(this, session, TEXT("the guest is Downed"), [this](FSession& current){
            if(AAwakenPlayerState* guest = hostStateOf(current, 0)){
                guest->setLifeState(E_PlayerLifeState::Downed);
            }
        });
        putAt(this, session, 0, caveCenter, TEXT("in the cave volume, Downed"));
        staysLocked(this, session, testCave, TEXT("a Downed player does not trigger"));
        once(this, session, TEXT("a line says why; then the guest is Healthy again"), [this, log](FSession& current){
            TestTrue(TEXT("lines about the life state"), log->count(TEXT("is not Healthy, so it does not count")) >= 1);
            rememberSpot(current, 0);
            if(AAwakenPlayerState* guest = hostStateOf(current, 0)){
                guest->setLifeState(E_PlayerLifeState::Healthy);
            }
        });
        waitForUnlock(this, session, testCave, TEXT("the recovery triggers the volume"));
        once(this, session, TEXT("without moving, once"), [this, log](FSession& current){
            TestTrue(TEXT("the guest stood still"), movedSince(current, 0) < 1.0);
            TestEqual(TEXT("granted once"), log->countGranted(testCave), 1);
            TestEqual(TEXT("warnings and errors"), log->countProblems(), 0);
        });
        finish(this, session);
        return true;
    }

    // ---------------------------------------------------------------- Awaken.Coop.AreaTrigger.SaveLoad

    UGameFlowSubsystem* gameFlowOf(FSession& session){
        const UGameInstance* game = session.hostWorld() != nullptr ? session.hostWorld()->GetGameInstance() : nullptr;
        return game != nullptr ? game->GetSubsystem<UGameFlowSubsystem>() : nullptr;
    }

    USaveSubsystem* saveOf(FSession& session){
        const UGameInstance* game = session.hostWorld() != nullptr ? session.hostWorld()->GetGameInstance() : nullptr;
        return game != nullptr ? game->GetSubsystem<USaveSubsystem>() : nullptr;
    }

    bool isInGame(FSession& session){
        const UGameFlowSubsystem* gameFlow = gameFlowOf(session);
        return gameFlow != nullptr && gameFlow->getState() == E_GameFlowState::InGame && ownPawn(session, -1) != nullptr
            && session.hostWorld()->GetAuthGameMode<AAwakenGameMode>() != nullptr;
    }

    bool isInMenu(FSession& session){
        const UGameFlowSubsystem* gameFlow = gameFlowOf(session);
        return gameFlow != nullptr && gameFlow->getState() == E_GameFlowState::MainMenu && session.hostWorld()->HasBegunPlay();
    }

    AWAKEN_COOP_TEST(FAreaTriggerSaveLoadCoopTest, "Awaken.Coop.AreaTrigger.SaveLoad")
    bool FAreaTriggerSaveLoadCoopTest::RunTest(const FString&){
        FSessionRef session = MakeShared<FSession>();
        session->guestCount = 0;
        session->isStandalone = true;
        // New Game is accepted only from a menu. /Game/04Maps/MainMenu still opens with the game's own GameMode, so the menu GameMode is asked for here.
        session->needsPawns = false;
        session->firstGameMode = AAwakenMainMenuGameMode::StaticClass();
        session->mapName = testMap;
        const FTriggerLogRef log = watchLog(session);
        // New Game and Reload open the test map instead of the game level. In memory only, for this test.
        UAwakenGameFlowSettings* settings = GetMutableDefault<UAwakenGameFlowSettings>();
        const TSoftObjectPtr<UWorld> previousLevel = settings->gameLevel;
        settings->gameLevel = TSoftObjectPtr<UWorld>(FSoftObjectPath(FString::Printf(TEXT("%s.TestMap_AreaTrigger"), testMap)));
        session->cleanups.Add([previousLevel](){
            GetMutableDefault<UAwakenGameFlowSettings>()->gameLevel = previousLevel;
        });
        start(this, session);

        step(this, session, TEXT("the Main Menu"), isInMenu, 30.0);
        once(this, session, TEXT("New Game in this test's own slot"), [this](FSession& current){
            USaveSubsystem* save = saveOf(current);
            if(save->slotHasFiles(testSlot)){
                save->deleteSlot(testSlot);   // left by an earlier run of this test that did not finish
            }
            TestTrue(TEXT("New Game is accepted"), gameFlowOf(current)->startNewGame(testSlot, FS_NewGameSettings()).success);
        });
        step(this, session, TEXT("the new world is running"), isInGame, 60.0);
        waitForUnlock(this, session, stoneWall, TEXT("the volume at the PlayerStart fired"));
        putAt(this, session, -1, part1Center, TEXT("in the Part 1 volume"));
        waitForUnlock(this, session, part1, TEXT("Standalone: a Story volume fires for the one player"));
        putAt(this, session, -1, caveCenter, TEXT("in the cave volume"));
        waitForUnlock(this, session, testCave, TEXT("Standalone: the cave volume fires"));
        wait(this, session, 0.5);
        once(this, session, TEXT("save"), [this](FSession& current){
            const APlayerController* controller = localController(current.hostWorld());
            const FS_SaveResult result = saveOf(current)->requestSaveSession(controller != nullptr ? controller->PlayerState : nullptr);
            TestTrue(FString::Printf(TEXT("the save is accepted %s"), *result.failReasonTag.ToString()), result.success);
        });
        step(this, session, TEXT("the save is written"), [](FSession& current){
            return !saveOf(current)->hasPendingSaves() && saveOf(current)->slotHasFiles(testSlot);
        }, 20.0);
        // Reload reads the slot from disk and opens the level again: the same path as Continue (UGameFlowSubsystem::readSlotThenTravel).
        once(this, session, TEXT("load the slot"), [this, log](FSession& current){
            log->clear();
            TestTrue(TEXT("accepted"), gameFlowOf(current)->requestReloadCurrentSlot().success);
            TestFalse(TEXT("it is loading"), isInGame(current));
        });
        step(this, session, TEXT("the saved world is running"), isInGame, 60.0);
        wait(this, session, 1.0);
        once(this, session, TEXT("the volumes are still spent"), [this](FSession& current){
            TestTrue(TEXT("the player is back in the cave"), FVector::Dist2D(ownPawn(current, -1)->GetActorLocation(), caveCenter) < 150.0);
            for(const TCHAR* tagName : {stoneWall, part1, testCave}){
                const AAreaTriggerVolume* volume = volumeFor(current.hostWorld(), tagName);
                TestTrue(FString::Printf(TEXT("%s is spent"), tagName), volume != nullptr && volume->isSpent());
            }
            const AAreaTriggerVolume* next = volumeFor(current.hostWorld(), part2);
            TestTrue(TEXT("Part 2 is still open"), next != nullptr && !next->isSpent());
        });
        putAt(this, session, -1, nowhere, TEXT("outside every volume"));
        putAt(this, session, -1, caveCenter, TEXT("in the cave volume again"));
        wait(this, session, 0.5);
        putAt(this, session, -1, part1Center, TEXT("in the Part 1 volume again"));
        wait(this, session, 0.5);
        putAt(this, session, -1, FVector::ZeroVector, TEXT("in the volume at the PlayerStart again"));
        wait(this, session, 0.5);
        once(this, session, TEXT("nothing is granted a second time"), [this, log](FSession&){
            TestEqual(TEXT("grants after the load"), log->count(TEXT("granted '")), 0);
            TestEqual(TEXT("refusals after the load"), log->count(TEXT("was refused")), 0);
        });
        putAt(this, session, -1, part2Center, TEXT("in the Part 2 volume"));
        waitForUnlock(this, session, part2, TEXT("Part 2 is judged on the restored set and granted"));
        once(this, session, TEXT("the test's slot is deleted"), [this](FSession& current){
            saveOf(current)->deleteSlot(testSlot);
            TestFalse(TEXT("files left"), saveOf(current)->slotHasFiles(testSlot));
        });
        finish(this, session);
        return true;
    }
}

#endif
