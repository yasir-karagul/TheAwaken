#include "AudioFramework/MusicDirector.h"

#include "AudioFramework/AudioSubsystem.h"
#include "AudioFramework/DA_AudioTuning.h"
#include "AudioFramework/DA_MusicRules.h"
#include "AudioFramework/02Tags/T_AudioFramework.h"
#include "TimeFramework/TimeSubsystem.h"
#include "WeatherFramework/WeatherSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

// ---------------------------------------------------------------------------------------------------------------
// The pure decision (Step 13)
// ---------------------------------------------------------------------------------------------------------------

E_MusicState FMusicDirectorLogic::decide(const FS_MusicInput& input, const UDA_MusicRules& rules){
    // A hard silence stays until the next request clears the flag.
    if(input.isSilenceHeld){
        return input.current;
    }

    E_MusicState desired = E_MusicState::None;
    if(input.isSceneActive){
        desired = E_MusicState::Scene;
    }else if(input.isInMenu){
        desired = E_MusicState::Menu;
    }else if(!input.isInWorld){
        return input.current;   // the gap between two worlds: no menu and no world, nothing changes
    }else{
        // The enter value when the state is lower, the exit value when it is the same or higher, so Combat is entered
        // at combatEnter and left only below combatExit.
        const bool isTensionOrHigher = input.current == E_MusicState::Tension || input.current == E_MusicState::Combat;
        const float tensionThreshold = isTensionOrHigher ? rules.tensionExit : rules.tensionEnter;
        const float combatThreshold = input.current == E_MusicState::Combat ? rules.combatExit : rules.combatEnter;
        if(input.danger > 0.0f && input.danger >= combatThreshold){
            desired = E_MusicState::Combat;
        }else if((input.danger > 0.0f && input.danger >= tensionThreshold) || input.isTensionLocation){
            desired = E_MusicState::Tension;
        }else{
            desired = E_MusicState::Calm;
        }
    }

    // The hold time delays a change, except into Scene or Menu, which always win: a cutscene must never wait for a
    // fight track to finish its hold.
    if(desired != input.current && desired != E_MusicState::Scene && desired != E_MusicState::Menu){
        if(input.secondsInCurrent < static_cast<double>(rules.getMinHoldSeconds(input.current))){
            return input.current;
        }
    }
    return desired;
}

// ---------------------------------------------------------------------------------------------------------------
// The director
// ---------------------------------------------------------------------------------------------------------------

void UMusicDirector::init(UAudioSubsystem* owner){
    subsystem = owner;
    stateStartedAt = FPlatformTime::Seconds();
    UGameInstance* gameInstance = owner != nullptr ? owner->GetGameInstance() : nullptr;
    if(gameInstance == nullptr){
        return;
    }
    const UDA_AudioTuning* tuning = owner->getTuning();
    const float period = tuning != nullptr ? tuning->musicSampleSeconds : 1.0f;
    gameInstance->GetTimerManager().SetTimer(sampleTimer, this, &UMusicDirector::evaluate, FMath::Max(period, 0.1f), true);

    // Stingers are short and must never be late: their sounds load now, in the background.
    if(const UDA_MusicRules* rules = UDA_MusicRules::get()){
        for(const FS_MusicStinger& stinger : rules->stingers){
            requestLoad(stinger.sound.ToSoftObjectPath());
        }
    }
    evaluate();   // the menu music starts at boot
}

void UMusicDirector::shutdown(){
    UAudioSubsystem* audio = subsystem.Get();
    UGameInstance* gameInstance = audio != nullptr ? audio->GetGameInstance() : nullptr;
    if(gameInstance != nullptr){
        gameInstance->GetTimerManager().ClearTimer(sampleTimer);
        gameInstance->GetTimerManager().ClearTimer(stingerDuckTimer);
    }
    stopLayers(0.0f);
    currentTrack.Reset();
    state = E_MusicState::None;
}

double UMusicDirector::getSecondsInState() const{
    return FPlatformTime::Seconds() - stateStartedAt;
}

void UMusicDirector::requestLoad(const FSoftObjectPath& path){
    if(!path.IsValid() || loadHandles.Contains(path)){
        return;
    }
    loadHandles.Add(path, UAssetManager::GetStreamableManager().RequestAsyncLoad(path));
}

void UMusicDirector::announce(E_MusicState oldState, E_MusicState newState) const{
    UAudioSubsystem* audio = subsystem.Get();
    UGameplayMessageSubsystem* messages = audio != nullptr ? audio->getMessages() : nullptr;
    if(messages == nullptr){
        return;
    }
    FS_AudioMusicStateMessage message;
    message.oldState = oldState;
    message.newState = newState;
    messages->BroadcastMessage(T_Audio_Music_StateChanged, message);   // local, nothing listens to it yet (Step 13)
}

FS_MusicContext UMusicDirector::buildContext() const{
    FS_MusicContext context;
    UAudioSubsystem* audio = subsystem.Get();
    if(audio == nullptr){
        return context;
    }
    context.locationTag = audio->getActiveLocationTag();
    context.sceneTag = sceneMusicTag;
    const UWorld* world = audio->getAudioWorld();
    const UTimeSubsystem* time = world != nullptr ? UTimeSubsystem::get(world) : nullptr;
    const UWeatherSubsystem* weather = world != nullptr ? UWeatherSubsystem::get(world) : nullptr;
    if(time != nullptr && time->isClockReady() && weather != nullptr && weather->isWeatherReady()){
        context.hasWorldValues = true;
        context.phase = time->getCurrentPhase();
        context.season = time->getCurrentSeason();
        context.weather = weather->getCurrentWeather();
    }
    return context;
}

void UMusicDirector::evaluate(){
    UAudioSubsystem* audio = subsystem.Get();
    const UDA_MusicRules* rules = UDA_MusicRules::get();
    if(audio == nullptr || rules == nullptr){
        return;   // no rules asset: no music
    }

    // A dev command forces a state until it is cleared. The debug view shows that it is forced.
    if(forcedState.IsSet()){
        const E_MusicState forced = forcedState.GetValue();
        if(forced == E_MusicState::None){
            if(state != E_MusicState::None){
                requestSilence();
            }
        }else{
            isSilenceHeld = false;
            changeState(forced);
        }
        return;
    }

    FS_MusicInput input;
    input.isSceneActive = isSceneActive;
    input.isInMenu = isInMenu;
    input.isInWorld = isInWorld;
    input.isSilenceHeld = isSilenceHeld;
    input.danger = audio->getDanger();
    input.isTensionLocation = rules->isTensionLocation(audio->getActiveLocationTag());
    input.current = state;
    input.secondsInCurrent = getSecondsInState();

    const E_MusicState next = FMusicDirectorLogic::decide(input, *rules);
    if(next != state){
        changeState(next);
    }
}

void UMusicDirector::changeState(E_MusicState next){
    if(next == state){
        return;
    }
    if(next == E_MusicState::None){
        requestSilence();
        return;
    }
    const UDA_MusicRules* rules = UDA_MusicRules::get();
    if(rules == nullptr){
        return;   // no rules asset: no music, one warning at boot from the data check
    }
    const FS_MusicRule* rule = rules->findRule(next, buildContext());
    if(rule == nullptr){
        return;
    }
    // Crossfade: the new track in over the rule's fade, the old one out over the same time. A track that is not
    // loaded yet keeps the old state's music and the change is tried again at the next evaluate().
    if(!startLayer(rule->track, rule->crossfadeSeconds)){
        return;
    }
    const E_MusicState previous = state;
    state = next;
    stateStartedAt = FPlatformTime::Seconds();
    announce(previous, next);
}

// The same two-component swap as the zone bed: a new component takes the track and fades in, the other fades out.
// Music goes through the Music sound class (set on the track asset), so the Music slider moves it.
// Returns false when the track is not loaded yet (it is requested), so the caller keeps the old state.
bool UMusicDirector::startLayer(const TSoftObjectPtr<USoundBase>& track, float fadeSeconds){
    UAudioSubsystem* audio = subsystem.Get();
    UWorld* world = audio != nullptr ? audio->getAudioWorld() : nullptr;
    if(world == nullptr){
        return false;
    }
    if(track.IsNull()){
        stopLayers(fadeSeconds);   // a rule with no track is silence
        currentTrack.Reset();
        return true;
    }
    // The director never plays a track that is already the current one.
    if(track.ToSoftObjectPath() == currentTrack && layerA.IsValid()){
        return true;
    }
    USoundBase* sound = track.Get();
    if(sound == nullptr){
        requestLoad(track.ToSoftObjectPath());
        return false;
    }
    // A music track survives a world change, so the Menu track is not cut when the game world loads.
    UAudioComponent* next = UGameplayStatics::CreateSound2D(world, sound, 1.0f, 1.0f, 0.0f, nullptr, true, true);
    if(next == nullptr){
        return false;
    }
    UAudioComponent* previous = layerA.Get();
    if(UAudioComponent* older = layerB.Get()){
        older->Stop();   // a third change arrived before the second fade finished
    }
    layerB = previous;
    layerA = next;
    next->FadeIn(fadeSeconds, 1.0f);
    if(previous != nullptr){
        if(fadeSeconds > 0.0f){
            previous->FadeOut(fadeSeconds, 0.0f);
        }else{
            previous->Stop();
        }
    }
    currentTrack = track.ToSoftObjectPath();
    return true;
}

void UMusicDirector::stopLayers(float fadeSeconds){
    for(TWeakObjectPtr<UAudioComponent>* layer : { &layerA, &layerB }){
        UAudioComponent* component = layer->Get();
        if(component != nullptr){
            if(fadeSeconds > 0.0f){
                component->FadeOut(fadeSeconds, 0.0f);
            }else{
                component->Stop();
            }
        }
        layer->Reset();
    }
}

void UMusicDirector::requestSilence(){
    isSilenceHeld = true;
    const UDA_MusicRules* rules = UDA_MusicRules::get();
    stopLayers(rules != nullptr ? rules->silenceFadeSeconds : 0.0f);
    currentTrack.Reset();
    if(state != E_MusicState::None){
        const E_MusicState previous = state;
        state = E_MusicState::None;
        stateStartedAt = FPlatformTime::Seconds();
        announce(previous, E_MusicState::None);
    }
}

void UMusicDirector::setForcedState(TOptional<E_MusicState> value){
    forcedState = value;
    if(value.IsSet()){
        evaluate();
    }
}

void UMusicDirector::onSceneStarted(const FGameplayTag& musicStateTag){
    isSilenceHeld = false;
    isSceneActive = true;
    sceneMusicTag = musicStateTag;
    const UDA_MusicRules* rules = UDA_MusicRules::get();
    const FS_MusicRule* rule = rules != nullptr ? rules->findRule(E_MusicState::Scene, buildContext()) : nullptr;
    if(rule != nullptr && rule->track.IsNull()){
        requestSilence();   // a scene rule with an empty track means silence for that scene
        return;
    }
    evaluate();
}

void UMusicDirector::onSceneEnded(){
    isSilenceHeld = false;
    isSceneActive = false;
    sceneMusicTag = FGameplayTag();
    evaluate();   // falls back to the normal table
}

void UMusicDirector::onLoadStarted(){
    isSilenceHeld = false;
    isSceneActive = false;
    sceneMusicTag = FGameplayTag();
    isInMenu = true;
    isInWorld = false;
    evaluate();   // crossfades to Menu music while the world loads
}

void UMusicDirector::onWorldReady(){
    isSilenceHeld = false;
    isInMenu = false;
    isInWorld = true;
    evaluate();   // the director leaves Menu
}

void UMusicDirector::playStinger(const FGameplayTag& stingerTag){
    UAudioSubsystem* audio = subsystem.Get();
    UWorld* world = audio != nullptr ? audio->getAudioWorld() : nullptr;
    const UDA_MusicRules* rules = UDA_MusicRules::get();
    if(world == nullptr || rules == nullptr){
        return;
    }
    const FS_MusicStinger* stinger = rules->findStinger(stingerTag);
    if(stinger == nullptr){
        UE_LOG(LogAwakenAudio, Warning, TEXT("playStinger: no stinger row for %s in DA_MusicRules"), *stingerTag.ToString());
        return;
    }
    USoundBase* sound = stinger->sound.Get();
    if(sound == nullptr){
        requestLoad(stinger->sound.ToSoftObjectPath());
        UE_LOG(LogAwakenAudio, Log, TEXT("playStinger skipped %s: the sound is not loaded yet, it was requested"), *stingerTag.ToString());
        return;
    }
    // A short one-shot on the Music class. It never starts a state change.
    UGameplayStatics::SpawnSound2D(world, sound, 1.0f, 1.0f, 0.0f, nullptr, false, true);

    // A brief duck of the current layer.
    const UDA_AudioTuning* tuning = audio->getTuning();
    UAudioComponent* layer = layerA.Get();
    UGameInstance* gameInstance = audio->GetGameInstance();
    if(tuning == nullptr || layer == nullptr || gameInstance == nullptr){
        return;
    }
    const float duckSeconds = stinger->duckSeconds > 0.0f ? stinger->duckSeconds : tuning->stingerDuckSeconds;
    layer->AdjustVolume(tuning->stingerDuckFadeSeconds, tuning->stingerDuckLevel);
    gameInstance->GetTimerManager().SetTimer(stingerDuckTimer, this, &UMusicDirector::restoreStingerDuck, FMath::Max(duckSeconds, 0.01f), false);
}

void UMusicDirector::restoreStingerDuck(){
    const UAudioSubsystem* audio = subsystem.Get();
    const UDA_AudioTuning* tuning = audio != nullptr ? audio->getTuning() : nullptr;
    if(UAudioComponent* layer = layerA.Get()){
        layer->AdjustVolume(tuning != nullptr ? tuning->stingerDuckFadeSeconds : 0.0f, 1.0f);
    }
}
