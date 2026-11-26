#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "GameplayTagContainer.h"
#include "Engine/TimerHandle.h"
#include "AudioFramework/00Enums/E_AudioFramework.h"
#include "AudioFramework/01Structs/S_AudioFramework.h"
#include "MusicDirector.generated.h"

struct FStreamableHandle;
class UAudioComponent;
class UAudioSubsystem;
class UDA_MusicRules;
class USoundBase;

// The pure part of the music decision (Step 13): one static function with no world, so a tier 1 test can run it.
class THEAWAKEN_API FMusicDirectorLogic{
public:
    // Returns the state to be in now. Applies the enter and exit thresholds and the minimum hold time.
    // In order, first match wins: Scene, Menu, Combat, Tension, Calm. It returns input.current when isSilenceHeld is
    // set, and when no row applies (the gap between two worlds, with no menu and no world).
    static E_MusicState decide(const FS_MusicInput& input, const UDA_MusicRules& rules);
};

// Music is a small state machine, not a playlist (Doc R09 3.8). A plain object owned by UAudioSubsystem, with no
// lifecycle of its own: it must die with the audio subsystem.
UCLASS()
class THEAWAKEN_API UMusicDirector : public UObject{
    GENERATED_BODY()

public:
    void init(UAudioSubsystem* owner);
    void shutdown();

    // Command. Called on a slow timer by the subsystem (tuning->musicSampleSeconds) and on the events below.
    void evaluate();

    // Events forwarded by the subsystem.
    void onSceneStarted(const FGameplayTag& musicStateTag);
    void onSceneEnded();
    void onLoadStarted();
    void onWorldReady();
    void playStinger(const FGameplayTag& stingerTag);

    // Command. A hard silence request: enters None. The next request (the events above) leaves it.
    void requestSilence();

    // Command. The dev override of Step 15: the state is forced while it is set. A hard None forces silence.
    void setForcedState(TOptional<E_MusicState> value);

    // Queries.
    E_MusicState getState() const{
        return state;
    }

    double getSecondsInState() const;

    bool isStateForced() const{
        return forcedState.IsSet();
    }

    bool getIsSilenceHeld() const{
        return isSilenceHeld;
    }

private:
    void changeState(E_MusicState next);
    bool startLayer(const TSoftObjectPtr<USoundBase>& track, float fadeSeconds);
    void stopLayers(float fadeSeconds);
    FS_MusicContext buildContext() const;
    void restoreStingerDuck();
    void requestLoad(const FSoftObjectPath& path);
    void announce(E_MusicState oldState, E_MusicState newState) const;

    TWeakObjectPtr<UAudioSubsystem> subsystem;
    E_MusicState state = E_MusicState::None;
    double stateStartedAt = 0.0;

    // The two music components crossfade, like the zone beds of Step 12.
    TWeakObjectPtr<UAudioComponent> layerA;
    TWeakObjectPtr<UAudioComponent> layerB;
    FSoftObjectPath currentTrack;

    bool isSceneActive = false;
    bool isSilenceHeld = false;
    bool isInMenu = true;      // true from boot until GameFlow.ReadyForGameplay, and again from GameFlow.LoadStarted
    bool isInWorld = false;
    FGameplayTag sceneMusicTag;
    TOptional<E_MusicState> forcedState;

    FTimerHandle sampleTimer;
    FTimerHandle stingerDuckTimer;
    TMap<FSoftObjectPath, TSharedPtr<FStreamableHandle>> loadHandles;   // keeps tracks and stingers in memory once asked for
};
