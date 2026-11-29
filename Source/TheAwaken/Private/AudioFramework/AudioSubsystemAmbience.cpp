#include "AudioFramework/AudioSubsystem.h"

#include "AudioFramework/AudioZone.h"
#include "AudioFramework/DA_AmbienceBed.h"
#include "AudioFramework/DA_AudioTuning.h"
#include "AudioFramework/02Tags/T_AudioFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "TimeFramework/01Structs/S_TimeFramework.h"
#include "TimeFramework/TimeSubsystem.h"
#include "WeatherFramework/01Structs/S_WeatherFramework.h"
#include "WeatherFramework/WeatherSubsystem.h"

#include "Components/AudioComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

// Audio zones, ambience, weather and thunder (Step 12). Ambience is layered beds that blend by parameters, so it never restarts.
// Three layers play at once: the zone bed, the weather beds, and the parameters every bed reads.

// ---------------------------------------------------------------------------------------------------------------
// Zones
// ---------------------------------------------------------------------------------------------------------------

void UAudioSubsystem::registerZone(AAudioZone* zone){
    if(zone != nullptr){
        zones.AddUnique(zone);
    }
}

void UAudioSubsystem::unregisterZone(AAudioZone* zone){
    zones.Remove(zone);
    if(activeZone.Get() == zone){
        setActiveZone(nullptr);
    }
}

// The listener samples once per listenerSampleSeconds, so no overlap events are used. This avoids collision profiles on
// a volume the engine treats as non-colliding, and a half second of lag disappears inside a blend of several seconds.
AAudioZone* UAudioSubsystem::findZoneAt(const FVector& location) const{
    AAudioZone* best = nullptr;
    for(const TWeakObjectPtr<AAudioZone>& weak : zones){
        AAudioZone* zone = weak.Get();
        if(zone == nullptr || !zone->EncompassesPoint(location)){
            continue;
        }
        if(best == nullptr || zone->zonePriority > best->zonePriority){
            best = zone;
        }
    }
    return best;
}

void UAudioSubsystem::setActiveZone(AAudioZone* zone){
    if(zone == activeZone.Get()){
        return;
    }
    activeZone = zone;
    startZoneBed();
}

FGameplayTag UAudioSubsystem::getActiveLocationTag() const{
    const AAudioZone* zone = activeZone.Get();
    return zone != nullptr ? zone->locationTag : FGameplayTag();
}

FString UAudioSubsystem::getActiveZoneName() const{
    const AAudioZone* zone = activeZone.Get();
    return zone != nullptr ? zone->GetName() : FString(TEXT("none"));
}

void UAudioSubsystem::sampleAmbience(const FVector& listenerLocation){
    setActiveZone(findZoneAt(listenerLocation));
    if(isZoneBedPending){
        startZoneBed();   // a bed that was not loaded yet is tried again here (Doc R09 3.1)
    }
    if(isWeatherBedPending){
        startWeatherBed(pendingWeatherType);
    }

    // WeatherStrength is a sampler input: Doc B14 has no message for it. The stronger of rain and snow drives it.
    const UWeatherSubsystem* weather = UWeatherSubsystem::get(getAudioWorld());
    if(weather != nullptr && weather->isWeatherReady()){
        setAmbienceInput(E_AmbienceInput::WeatherStrength, FMath::Max(weather->getRainStrength(), weather->getSnowStrength()));
    }
    // Wind is blocked: AEnvironmentManager has no public wind getter. Ask the B21 owner for getWindStrength(), then add
    // one setAmbienceInput(E_AmbienceInput::Wind, ...) here.
}

// ---------------------------------------------------------------------------------------------------------------
// Beds and parameters
// ---------------------------------------------------------------------------------------------------------------

UDA_AmbienceBed* UAudioSubsystem::getReadyBed(const TSoftObjectPtr<UDA_AmbienceBed>& soft){
    if(soft.IsNull()){
        return nullptr;
    }
    UDA_AmbienceBed* bed = soft.Get();
    if(bed == nullptr){
        requestAssetLoad(soft.ToSoftObjectPath());   // the bed asset first, its loop sound next
        return nullptr;
    }
    if(!bed->loop.IsNull() && !bed->loop.IsValid()){
        requestAssetLoad(bed->loop.ToSoftObjectPath());
        return nullptr;
    }
    return bed;
}

void UAudioSubsystem::applyInputsToBed(const FS_PlayingBed& playing, const E_AmbienceInput* onlyInput) const{
    UAudioComponent* component = playing.component.Get();
    const UDA_AmbienceBed* bed = playing.bed.Get();
    if(component == nullptr || bed == nullptr){
        return;
    }
    for(const FS_AmbienceBinding& binding : bed->bindings){
        if(onlyInput != nullptr && binding.input != *onlyInput){
            continue;
        }
        if(const float* value = ambienceInputs.Find(binding.input)){
            component->SetFloatParameter(binding.parameterName, *value);
        }
    }
}

// Beds go through the Ambience sound class (the class is set on the loop asset), so the Ambient slider moves them.
UAudioComponent* UAudioSubsystem::spawnBed(UDA_AmbienceBed* bed, float blendSeconds){
    UWorld* world = getAudioWorld();
    USoundBase* loop = bed != nullptr ? bed->loop.Get() : nullptr;
    if(world == nullptr || loop == nullptr){
        return nullptr;
    }
    UAudioComponent* component = UGameplayStatics::CreateSound2D(world, loop, 1.0f, 1.0f, 0.0f, nullptr, false, true);
    if(component == nullptr){
        return nullptr;
    }
    FS_PlayingBed playing;
    playing.component = component;
    playing.bed = bed;
    applyInputsToBed(playing, nullptr);   // every stored input, so the bed starts with the right parameters
    component->FadeIn(blendSeconds, 1.0f);
    return component;
}

void UAudioSubsystem::fadeOutBed(UAudioComponent* component, float seconds){
    if(component == nullptr){
        return;
    }
    if(seconds > 0.0f){
        component->FadeOut(seconds, 0.0f);
    }else{
        component->Stop();
    }
}

void UAudioSubsystem::setAmbienceInput(E_AmbienceInput input, float value){
    const float* existing = ambienceInputs.Find(input);
    if(existing != nullptr && FMath::IsNearlyEqual(*existing, value)){
        return;   // the sampler calls this every 0.5 s: only a change reaches the beds
    }
    ambienceInputs.Add(input, value);
    applyInputsToBed(zoneBed, &input);
    for(const TPair<E_WeatherType, FS_PlayingBed>& pair : weatherBeds){
        applyInputsToBed(pair.Value, &input);
    }
}

float UAudioSubsystem::getAmbienceInput(E_AmbienceInput input) const{
    const float* value = ambienceInputs.Find(input);
    return value != nullptr ? *value : 0.0f;
}

// Crossfades the zone bed. Two slots, so a blend is a fade out of one and a fade in of the other.
void UAudioSubsystem::startZoneBed(){
    const float defaultBlend = tuning != nullptr ? tuning->zoneBlendSeconds : 0.0f;
    AAudioZone* zone = activeZone.Get();

    if(zone == nullptr || zone->bed.IsNull()){
        // Left every zone, or a zone with no bed: the current bed fades out.
        isZoneBedPending = false;
        if(zoneBed.component.IsValid()){
            if(UAudioComponent* older = zoneBedFading.component.Get()){
                older->Stop();
            }
            zoneBedFading = zoneBed;
            fadeOutBed(zoneBedFading.component.Get(), defaultBlend);
            zoneBed = FS_PlayingBed();
        }
        return;
    }

    UDA_AmbienceBed* bed = getReadyBed(zone->bed);
    if(bed == nullptr){
        isZoneBedPending = true;   // not loaded yet: tried again on the next sample
        return;
    }
    isZoneBedPending = false;
    if(zoneBed.bed.Get() == bed && zoneBed.component.IsValid()){
        return;   // two zones sharing a bed: it keeps playing, no restart
    }

    const float blend = bed->blendSeconds > 0.0f ? bed->blendSeconds : defaultBlend;
    if(UAudioComponent* older = zoneBedFading.component.Get()){
        older->Stop();   // a third blend arrived before the second finished
    }
    zoneBedFading = zoneBed;
    fadeOutBed(zoneBedFading.component.Get(), blend);
    zoneBed.component = spawnBed(bed, blend);
    zoneBed.bed = bed;
}

// ---------------------------------------------------------------------------------------------------------------
// Weather beds
// ---------------------------------------------------------------------------------------------------------------

void UAudioSubsystem::stopWeatherBeds(){
    const float blend = tuning != nullptr ? tuning->weatherBlendSeconds : 0.0f;
    for(const TPair<E_WeatherType, FS_PlayingBed>& pair : weatherBeds){
        const float seconds = pair.Value.bed.IsValid() && pair.Value.bed->blendSeconds > 0.0f ? pair.Value.bed->blendSeconds : blend;
        fadeOutBed(pair.Value.component.Get(), seconds);
    }
    weatherBeds.Reset();
}

void UAudioSubsystem::startWeatherBed(E_WeatherType type){
    const TSoftObjectPtr<UDA_AmbienceBed>* soft = tuning != nullptr ? tuning->weatherBeds.Find(type) : nullptr;
    if(soft == nullptr || soft->IsNull()){
        isWeatherBedPending = false;
        stopWeatherBeds();   // Clear has no bed
        return;
    }
    UDA_AmbienceBed* bed = getReadyBed(*soft);
    if(bed == nullptr){
        pendingWeatherType = type;
        isWeatherBedPending = true;   // not loaded yet: tried again on the next sample
        return;
    }
    isWeatherBedPending = false;

    // A bed that is already playing for the new type is kept, so Rain to Storm raises the strength without a restart.
    FS_PlayingBed kept;
    for(auto it = weatherBeds.CreateIterator(); it; ++it){
        if(it->Value.bed.Get() == bed && it->Value.component.IsValid()){
            kept = it->Value;
            it.RemoveCurrent();
            break;
        }
    }
    stopWeatherBeds();   // every other weather bed fades out over weatherBlendSeconds
    if(kept.component.IsValid()){
        weatherBeds.Add(type, kept);
        return;
    }
    const float blend = bed->blendSeconds > 0.0f ? bed->blendSeconds : (tuning != nullptr ? tuning->weatherBlendSeconds : 0.0f);
    FS_PlayingBed started;
    started.component = spawnBed(bed, blend);
    started.bed = bed;
    if(started.component.IsValid()){
        weatherBeds.Add(type, started);
    }
}

void UAudioSubsystem::stopAllBeds(){
    if(UAudioComponent* component = zoneBed.component.Get()){
        component->Stop();
    }
    if(UAudioComponent* component = zoneBedFading.component.Get()){
        component->Stop();
    }
    zoneBed = FS_PlayingBed();
    zoneBedFading = FS_PlayingBed();
    for(const TPair<E_WeatherType, FS_PlayingBed>& pair : weatherBeds){
        if(UAudioComponent* component = pair.Value.component.Get()){
            component->Stop();
        }
    }
    weatherBeds.Reset();
    isZoneBedPending = false;
    isWeatherBedPending = false;
}

// Starts the inputs and the weather bed from the live world. Called when a world is ready and when a listener attaches.
void UAudioSubsystem::syncAmbienceFromWorld(){
    const UWorld* world = getAudioWorld();
    if(world == nullptr){
        return;
    }
    const UTimeSubsystem* time = UTimeSubsystem::get(world);
    if(time != nullptr && time->isClockReady()){
        setAmbienceInput(E_AmbienceInput::Phase, static_cast<float>(static_cast<uint8>(time->getCurrentPhase())));
        setAmbienceInput(E_AmbienceInput::Season, static_cast<float>(static_cast<uint8>(time->getCurrentSeason())));
    }
    const UWeatherSubsystem* weather = UWeatherSubsystem::get(world);
    if(weather != nullptr && weather->isWeatherReady()){
        const E_WeatherType type = weather->getCurrentWeather();
        setAmbienceInput(E_AmbienceInput::WeatherType, static_cast<float>(static_cast<uint8>(type)));
        startWeatherBed(type);
    }
}

void UAudioSubsystem::onWeatherChanged(FGameplayTag channel, const FS_WeatherChangedMessage& message){
    setAmbienceInput(E_AmbienceInput::WeatherType, static_cast<float>(static_cast<uint8>(message.newType)));
    startWeatherBed(message.newType);
}

void UAudioSubsystem::onPhaseChanged(FGameplayTag channel, const FS_TimePhaseChangedMessage& message){
    setAmbienceInput(E_AmbienceInput::Phase, static_cast<float>(static_cast<uint8>(message.newPhase)));
}

void UAudioSubsystem::onSeasonChanged(FGameplayTag channel, const FS_TimeSeasonChangedMessage& message){
    setAmbienceInput(E_AmbienceInput::Season, static_cast<float>(static_cast<uint8>(message.newSeason)));
}

// ---------------------------------------------------------------------------------------------------------------
// Thunder
// ---------------------------------------------------------------------------------------------------------------

// The flash is local and not synchronised between machines, and neither is the thunder. The direction and the distance
// are chosen once per flash by the environment manager, so the bolt and the thunder agree (Doc B21 B.5).
void UAudioSubsystem::onLightningFlash(FGameplayTag channel, const FS_LightningFlashMessage& message){
    UGameInstance* gameInstance = GetGameInstance();
    if(gameInstance == nullptr || tuning == nullptr){
        return;
    }
    FTimerManager& timers = gameInstance->GetTimerManager();
    pendingThunder.RemoveAll([&timers](const FTimerHandle& handle){
        return !timers.IsTimerActive(handle);   // keep the list to the thunder still on its way
    });
    const float delaySeconds = message.distance / FMath::Max(tuning->thunderSpeed, 1.0f);
    const FVector place = getListenerLocation() + message.direction.GetSafeNormal() * message.distance;
    FTimerDelegate delegate = FTimerDelegate::CreateUObject(this, &UAudioSubsystem::playThunder, place);
    FTimerHandle handle;
    timers.SetTimer(handle, delegate, FMath::Max(delaySeconds, 0.01f), false);
    pendingThunder.Add(handle);   // cleared on a world change, so thunder never plays in the menu
}

void UAudioSubsystem::playThunder(FVector place){
    if(tuning != nullptr && tuning->thunderSoundTag.IsValid()){
        playSoundAtLocation(tuning->thunderSoundTag, place, T_Audio_Source_Weather);
    }
}

void UAudioSubsystem::cancelPendingThunder(){
    if(UGameInstance* gameInstance = GetGameInstance()){
        FTimerManager& timers = gameInstance->GetTimerManager();
        for(FTimerHandle& handle : pendingThunder){
            timers.ClearTimer(handle);
        }
    }
    pendingThunder.Reset();
}
