// Private/CoopTests/CoopTestHarness.h
// SIM-TEST-002 / SIM-TEST-003: a real co-op session for automation tests. One editor process runs PIE as a listen server (the host) plus
// guest clients, every world with its own net driver over loopback, so replication, RPCs, dormancy and conditions run for real. A test is a
// chain of latent steps; each step runs once per editor frame until it returns true or times out.
//
// Run: UnrealEditor-Cmd TheAwaken.uproject -ExecCmds="Automation RunTests Awaken.Coop.;Quit" -TestExit="Automation Test Queue Empty" -nullrhi
// (SimTestReports/runs/COOP/scripts/coop_tests.ps1).
#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "Engine/World.h"
#include "EngineUtils.h"

class APlayerController;
class APlayerState;
class AAwakenPlayerState;
class ULevelEditorPlaySettings;
struct FS_CosmeticEvent;

namespace AwakenCoop{
    // What the steps of one test share. Created by the test, kept alive by the latent commands.
    struct FSession{
        int32 guestCount = 2;
        FString mapName = TEXT("/Game/TestMap");
        bool needsPawns = true;
        bool isStandalone = false;   // Play Standalone: one player, no net driver. guestCount must be 0; `host` is that one world.
        UClass* firstGameMode = nullptr;   // the GameMode of the first level only (null: the level's own)

        TWeakObjectPtr<UWorld> host;
        TArray<TWeakObjectPtr<UWorld>> guests;   // PIE instance order
        bool failed = false;
        TStrongObjectPtr<ULevelEditorPlaySettings> playSettings;

        // Scratch space for the test's own steps.
        TMap<FName, FGuid> ids;
        TMap<FName, double> numbers;
        TMap<FName, FVector> points;
        TArray<TWeakObjectPtr<AActor>> spawned;   // host actors the test made; destroyed before PIE ends
        TArray<TFunction<void()>> cleanups;       // run by FEndSession before PIE ends

        UWorld* hostWorld() const{
            return host.Get();
        }
        UWorld* guestWorld(int32 index) const{
            return guests.IsValidIndex(index) ? guests[index].Get() : nullptr;
        }
        // Re-reads the PIE world contexts. True when the host and every guest world exist.
        bool refreshWorlds();
        void fail(FAutomationTestBase* test, const FString& why);
    };
    using FSessionRef = TSharedRef<FSession>;

    // ---- lookups ----
    APlayerController* localController(UWorld* world);
    AAwakenPlayerState* localPlayerState(UWorld* world);
    // The copy, in `world`, of the player whose PlayerId is playerId.
    AAwakenPlayerState* playerStateById(UWorld* world, int32 playerId);
    // The host's controller for a guest (by PlayerId).
    APlayerController* hostControllerFor(UWorld* hostWorld, int32 playerId);
    // The pawn of a player as the host sees it (null if none).
    APawn* hostPawnOf(const FSession& session, int32 guestIndex);   // -1 = the host's own player

    template<class T>
    TArray<T*> actorsOf(UWorld* world){
        TArray<T*> found;
        if(world != nullptr){
            for(TActorIterator<T> it(world); it; ++it){
                if(IsValid(*it)){
                    found.Add(*it);
                }
            }
        }
        return found;
    }

    // ---- latent commands ----
    // Opens the map in the editor and starts PIE: a listen server plus guestCount clients in this process.
    class FStartSession : public IAutomationLatentCommand{
    public:
        FStartSession(FAutomationTestBase* inTest, FSessionRef inSession) : test(inTest), session(inSession){}
        virtual bool Update() override;
    private:
        FAutomationTestBase* test;
        FSessionRef session;
        int32 phase = 0;
        double phaseStart = 0.0;
    };

    // Waits until every guest is connected: each world has every PlayerState (and pawns, if needsPawns).
    class FWaitReady : public IAutomationLatentCommand{
    public:
        FWaitReady(FAutomationTestBase* inTest, FSessionRef inSession, double inTimeout = 90.0) : test(inTest), session(inSession), timeout(inTimeout){}
        virtual bool Update() override;
    private:
        FAutomationTestBase* test;
        FSessionRef session;
        double timeout;
        double startTime = -1.0;
        double readySince = -1.0;
    };

    // Runs body every frame until it returns true. Past timeout seconds the test fails and the later steps are skipped.
    class FStep : public IAutomationLatentCommand{
    public:
        FStep(FAutomationTestBase* inTest, FSessionRef inSession, const FString& inLabel, TFunction<bool(FSession&)>&& inBody, double inTimeout)
            : test(inTest), session(inSession), label(inLabel), body(MoveTemp(inBody)), timeout(inTimeout){}
        virtual bool Update() override;
    private:
        FAutomationTestBase* test;
        FSessionRef session;
        FString label;
        TFunction<bool(FSession&)> body;
        double timeout;
        double startTime = -1.0;
    };

    // Checks every frame for `seconds` that holds stays true (a value must NOT arrive). Fails on the first frame it is false.
    class FHold : public IAutomationLatentCommand{
    public:
        FHold(FAutomationTestBase* inTest, FSessionRef inSession, const FString& inLabel, TFunction<bool(FSession&)>&& inHolds, double inSeconds)
            : test(inTest), session(inSession), label(inLabel), holds(MoveTemp(inHolds)), seconds(inSeconds){}
        virtual bool Update() override;
    private:
        FAutomationTestBase* test;
        FSessionRef session;
        FString label;
        TFunction<bool(FSession&)> holds;
        double seconds;
        double startTime = -1.0;
    };

    // Runs the cleanups, destroys the host actors the test spawned, ends PIE and waits until every PIE world is gone.
    class FEndSession : public IAutomationLatentCommand{
    public:
        FEndSession(FAutomationTestBase* inTest, FSessionRef inSession) : test(inTest), session(inSession){}
        virtual bool Update() override;
    private:
        FAutomationTestBase* test;
        FSessionRef session;
        int32 phase = 0;
        double phaseStart = 0.0;
    };

    // ---- sugar ----
    void start(FAutomationTestBase* test, const FSessionRef& session);
    void step(FAutomationTestBase* test, const FSessionRef& session, const FString& label, TFunction<bool(FSession&)>&& body, double timeout = 15.0);
    // A step that runs once (always "done").
    void once(FAutomationTestBase* test, const FSessionRef& session, const FString& label, TFunction<void(FSession&)>&& body);
    void hold(FAutomationTestBase* test, const FSessionRef& session, const FString& label, TFunction<bool(FSession&)>&& holds, double seconds);
    void wait(FAutomationTestBase* test, const FSessionRef& session, double seconds);
    void finish(FAutomationTestBase* test, const FSessionRef& session);
    // One more guest joins the running session (the editor's late join), then waits until everyone is connected.
    void joinLate(FAutomationTestBase* test, const FSessionRef& session);

    // ---- shared fixtures ----
    // The project has no cosmetic event content yet (K56): the host would drop every cosmetic event ("No rule for ..."). When the host has no
    // rule table, give it one Default row (a wide radius, no rate limit) so the events of D7 and D9 reach the guests. Real content wins.
    void ensureCosmeticRules(UWorld* hostWorld);
    // Records every cosmetic event that reaches this world's game instance (T_Cosmetic_Received), host or guest. Returns the list to read.
    TSharedRef<TArray<FS_CosmeticEvent>> recordCosmeticEvents(FSession& session, UWorld* world);
    // Records the actors spawned in this world from now on (class filter optional).
    TSharedRef<TArray<TWeakObjectPtr<AActor>>> recordSpawns(FSession& session, UWorld* world, UClass* filter = nullptr);
}

// Content gaps (no Difficulty profiles, no Survival tuning, no UI config, no cosmetic table: K1, K56, K64) log errors in every PIE start.
// They are known and listed in IMPLEMENTATION_STATUS; the co-op tests check their own assertions only.
class FAwakenCoopTestBase : public FAutomationTestBase{
public:
    FAwakenCoopTestBase(const FString& inName, const bool bInComplexTask) : FAutomationTestBase(inName, bInComplexTask){}
    virtual bool SuppressLogErrors() override{
        return true;
    }
    virtual bool SuppressLogWarnings() override{
        return true;
    }
};

#define AWAKEN_COOP_TEST(TClass, PrettyName) \
    IMPLEMENT_CUSTOM_SIMPLE_AUTOMATION_TEST(TClass, FAwakenCoopTestBase, PrettyName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

#endif
