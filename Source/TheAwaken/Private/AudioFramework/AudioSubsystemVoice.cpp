#include "AudioFramework/AudioSubsystem.h"

#include "AudioFramework/DA_AudioTuning.h"
#include "AudioFramework/DA_VoicePool.h"
#include "AudioFramework/02Tags/T_AudioFramework.h"
#include "LocalizationFramework/LocalizationService.h"

#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundConcurrency.h"
#include "TimerManager.h"

// Voice (Step 9): three priority classes, one voice per speaker, a limit on simultaneous voices, subtitles and the voice language.

namespace{
    void raiseVoiceEnded(UGameplayMessageSubsystem* messages, AActor* speaker, FName textKey, E_VoiceEndResult result){
        if(messages == nullptr){
            return;
        }
        FS_AudioVoiceEndedMessage message;
        message.speaker = speaker;
        message.textKey = textKey;
        message.result = result;
        messages->BroadcastMessage(T_Audio_Voice_Ended, message);
    }
}

FS_AudioResult UAudioSubsystem::playVoice(FGameplayTag voiceTag, AActor* speaker, E_VoicePriority priority){
    return playVoiceInternal(voiceTag, speaker, priority, false);
}

FS_AudioResult UAudioSubsystem::playVoiceHeardByTalker(FGameplayTag voiceTag, AActor* speaker, E_VoicePriority priority){
    return playVoiceInternal(voiceTag, speaker, priority, true);
}

const UDA_VoicePool* UAudioSubsystem::resolveVoicePool(const FGameplayTag& voiceTag, FGameplayTag& failReason){
    if(const TObjectPtr<UDA_VoicePool>* cached = voicePoolCache.Find(voiceTag)){
        return cached->Get();
    }
    if(!voiceTag.IsValid() || !UAssetManager::IsInitialized()){
        failReason = T_Audio_FailReason_UnregisteredSoundTag;
        return nullptr;
    }
    const FSoftObjectPath path = UAssetManager::Get().GetPrimaryAssetPath(UDA_VoicePool::makeAssetId(voiceTag));
    if(!path.IsValid()){
        failReason = T_Audio_FailReason_UnregisteredSoundTag;
        return nullptr;
    }
    UDA_VoicePool* pool = Cast<UDA_VoicePool>(path.TryLoad());
    if(pool == nullptr || pool->lines.Num() == 0){
        failReason = T_Audio_FailReason_SoundAssetUnresolved;
        return nullptr;
    }
    voicePoolCache.Add(voiceTag, pool);
    return pool;
}

int32 UAudioSubsystem::findVoiceBySpeaker(const AActor* speaker) const{
    if(speaker == nullptr){
        return INDEX_NONE;
    }
    for(int32 index = 0; index < activeVoices.Num(); index++){
        if(activeVoices[index].speaker.Get() == speaker){
            return index;
        }
    }
    return INDEX_NONE;
}

FS_AudioResult UAudioSubsystem::playVoiceInternal(const FGameplayTag& voiceTag, AActor* speaker, E_VoicePriority priority, bool isHeardByTalker){
    FS_AudioResult result;
    // No output device: an invalid handle at once, and not an error.
    if(GEngine == nullptr || GEngine->GetMainAudioDeviceRaw() == nullptr){
        return result;
    }
    // The loading-cover gate (Step 14, item 6), before the first rule: a quiet skip.
    if(isCoverBlocking(T_Audio_Source_Voice)){
        return result;
    }
    UWorld* world = getAudioWorld();
    UGameInstance* gameInstance = GetGameInstance();
    if(world == nullptr || gameInstance == nullptr){
        return result;
    }
    UGameplayMessageSubsystem* messages = getMessages();

    // 1. The pool for the tag must exist.
    const UDA_VoicePool* pool = resolveVoicePool(voiceTag, result.failReason);
    if(pool == nullptr){
        UE_LOG(LogAwakenAudio, Warning, TEXT("[%s] playVoice refused %s: %s"), *roleName(), *voiceTag.ToString(), *result.failReason.ToString());
        return result;
    }

    // 2. A speaker that is already speaking is never interrupted by an equal or lower class. A higher class cuts it.
    const int32 busyIndex = findVoiceBySpeaker(speaker);
    if(busyIndex != INDEX_NONE){
        if(priority > activeVoices[busyIndex].priority){
            endVoice(busyIndex, E_VoiceEndResult::Interrupted);
        }else{
            result.failReason = T_Audio_FailReason_SpeakerBusy;
            UE_LOG(LogAwakenAudio, Log, TEXT("[%s] playVoice refused %s: %s"), *roleName(), *voiceTag.ToString(), *result.failReason.ToString());
            return result;
        }
    }

    // 3. The voice limit. Only voices inside hearingDistance of the listener count toward maxVoices.
    const double now = FPlatformTime::Seconds();
    if(tuning != nullptr){
        const FVector listenerLocation = getListenerLocation();
        auto distanceOf = [&listenerLocation](const AActor* actor){
            return actor != nullptr ? static_cast<float>(FVector::Dist(actor->GetActorLocation(), listenerLocation)) : 0.0f;
        };
        const float newDistance = isHeardByTalker ? 0.0f : distanceOf(speaker);
        if(newDistance <= tuning->hearingDistance){
            TArray<FS_VoiceCandidate> candidates;
            TArray<int32> voiceIndices;
            for(int32 index = 0; index < activeVoices.Num(); index++){
                const float distance = distanceOf(activeVoices[index].speaker.Get());
                if(distance <= tuning->hearingDistance){
                    FS_VoiceCandidate candidate;
                    candidate.priority = activeVoices[index].priority;
                    candidate.distance = distance;
                    candidate.startTime = activeVoices[index].startTime;
                    candidates.Add(candidate);
                    voiceIndices.Add(index);
                }
            }
            if(candidates.Num() >= tuning->maxVoices){
                FS_VoiceCandidate newcomer;
                newcomer.priority = priority;
                newcomer.distance = newDistance;
                newcomer.startTime = now;
                candidates.Add(newcomer);
                const int32 dropped = chooseVoiceToDrop(candidates);
                if(dropped == candidates.Num() - 1){
                    result.failReason = T_Audio_FailReason_VoiceLimitReached;
                    UE_LOG(LogAwakenAudio, Log, TEXT("[%s] playVoice refused %s: %s (the new voice is the one dropped)"), *roleName(), *voiceTag.ToString(), *result.failReason.ToString());
                    return result;
                }
                UE_LOG(LogAwakenAudio, Log, TEXT("[%s] voice limit: dropped %s to make room for %s"), *roleName(),
                    *activeVoices[voiceIndices[dropped]].voiceTag.ToString(), *voiceTag.ToString());
                endVoice(voiceIndices[dropped], E_VoiceEndResult::Interrupted);
            }
        }
    }

    // 4. The pool picks a line that was not the last one played.
    int32 lineIndex = 0;
    if(pool->lines.Num() > 1){
        TArray<int32> choices;
        for(int32 index = 0; index < pool->lines.Num(); index++){
            choices.Add(index);
        }
        if(const int32* last = lastPickedVoiceLine.Find(voiceTag)){
            choices.Remove(*last);
        }
        lineIndex = choices[FMath::RandRange(0, choices.Num() - 1)];
    }
    lastPickedVoiceLine.Add(voiceTag, lineIndex);
    const FS_VoiceLine& line = pool->lines[lineIndex];

    // 5. The voice language is chosen per line: the culture entry when the culture has a voice and the entry exists.
    TSoftObjectPtr<USoundBase> soundSoft = line.sound;
    if(const ULocalizationService* localization = gameInstance->GetSubsystem<ULocalizationService>()){
        const FName culture = localization->getActiveCulture();
        if(localization->hasVoice(culture)){
            const TSoftObjectPtr<USoundBase>* byCulture = line.soundByCulture.Find(culture);
            if(byCulture != nullptr && !byCulture->IsNull()){
                soundSoft = *byCulture;
            }
        }
    }

    // A sound that is not loaded is skipped, never waited for. The skipped line still ends, so a dialogue never waits on it.
    USoundBase* sound = nullptr;
    if(!soundSoft.IsNull()){
        const bool isAttenuationReady = pool->attenuation.IsNull() || pool->attenuation.IsValid();
        const bool isConcurrencyReady = pool->concurrency.IsNull() || pool->concurrency.IsValid();
        if(!soundSoft.IsValid() || !isAttenuationReady || !isConcurrencyReady){
            requestAssetLoad(soundSoft.ToSoftObjectPath());
            requestAssetLoad(pool->attenuation.ToSoftObjectPath());
            requestAssetLoad(pool->concurrency.ToSoftObjectPath());
            result.failReason = T_Audio_FailReason_SoundAssetUnresolved;
            UE_LOG(LogAwakenAudio, Log, TEXT("[%s] playVoice skipped %s: the asset is not loaded yet, it was requested"), *roleName(), *voiceTag.ToString());
            raiseVoiceEnded(messages, speaker, line.textKey, E_VoiceEndResult::Interrupted);
            return result;
        }
        sound = soundSoft.Get();
    }

    // 6. The line plays.
    UAudioComponent* component = nullptr;
    if(sound != nullptr){
        USceneComponent* root = speaker != nullptr ? speaker->GetRootComponent() : nullptr;
        if(isHeardByTalker || root == nullptr){
            component = UGameplayStatics::SpawnSound2D(world, sound, 1.0f, 1.0f, 0.0f, pool->concurrency.Get(), false, true);
        }else{
            component = UGameplayStatics::SpawnSoundAttached(sound, root, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, false,
                1.0f, 1.0f, 0.0f, pool->attenuation.Get(), pool->concurrency.Get(), true);
        }
        if(component == nullptr){
            result.failReason = T_Audio_FailReason_ConcurrencyLimitReached;
            UE_LOG(LogAwakenAudio, Log, TEXT("[%s] playVoice refused %s: %s"), *roleName(), *voiceTag.ToString(), *result.failReason.ToString());
            raiseVoiceEnded(messages, speaker, line.textKey, E_VoiceEndResult::Interrupted);
            return result;
        }
    }

    FS_ActiveVoice voice;
    voice.id = nextHandleId++;
    voice.speaker = speaker;
    voice.voiceTag = voiceTag;
    voice.priority = priority;
    voice.startTime = now;
    voice.textKey = line.textKey;
    voice.component = component;
    voice.durationSeconds = sound != nullptr ? sound->GetDuration() : 0.0f;
    voice.isDucking = priority == E_VoicePriority::Dialogue || priority == E_VoicePriority::Combat;
    if(component != nullptr){
        component->OnAudioFinishedNative.AddUObject(this, &UAudioSubsystem::onVoiceFinished);
    }else{
        // A line with a text key and no sound lasts textOnlyLineSeconds, then ends with Finished (Step 9, proposed).
        const float seconds = tuning != nullptr ? tuning->textOnlyLineSeconds : 0.0f;
        FTimerDelegate delegate = FTimerDelegate::CreateUObject(this, &UAudioSubsystem::onTextOnlyVoiceEnded, voice.id);
        gameInstance->GetTimerManager().SetTimer(voice.textOnlyTimer, delegate, FMath::Max(seconds, 0.01f), false);
    }
    activeVoices.Add(voice);
    if(voice.isDucking){
        changeDuckCount(1);
    }

    // Doc B17 shows the subtitle when SubtitlesEnabled is on and reads the text by the key, so the key is always sent.
    if(messages != nullptr){
        FS_AudioVoiceStartedMessage started;
        started.speaker = speaker;
        started.textKey = line.textKey;
        started.durationSeconds = voice.durationSeconds;
        messages->BroadcastMessage(T_Audio_Voice_Started, started);
    }

    result.handle.id = voice.id;
    result.handle.component = component;
    UE_LOG(LogAwakenAudio, Verbose, TEXT("[%s] voice %s started on %s"), *roleName(), *voiceTag.ToString(), *GetNameSafe(speaker));
    return result;
}

void UAudioSubsystem::endVoice(int32 index, E_VoiceEndResult result){
    if(!activeVoices.IsValidIndex(index)){
        return;
    }
    // Remove first, then stop: a stop may call back into onVoiceFinished, which must not find the entry again.
    FS_ActiveVoice voice = activeVoices[index];
    activeVoices.RemoveAt(index);
    if(UGameInstance* gameInstance = GetGameInstance()){
        gameInstance->GetTimerManager().ClearTimer(voice.textOnlyTimer);
    }
    if(UAudioComponent* component = voice.component.Get()){
        component->OnAudioFinishedNative.RemoveAll(this);
        if(result == E_VoiceEndResult::Interrupted){
            component->Stop();
        }
    }
    if(voice.isDucking){
        changeDuckCount(-1);
    }
    raiseVoiceEnded(getMessages(), voice.speaker.Get(), voice.textKey, result);
}

void UAudioSubsystem::onVoiceFinished(UAudioComponent* component){
    for(int32 index = 0; index < activeVoices.Num(); index++){
        if(activeVoices[index].component.Get() == component){
            endVoice(index, E_VoiceEndResult::Finished);
            return;
        }
    }
}

void UAudioSubsystem::onTextOnlyVoiceEnded(int32 voiceId){
    for(int32 index = 0; index < activeVoices.Num(); index++){
        if(activeVoices[index].id == voiceId){
            endVoice(index, E_VoiceEndResult::Finished);
            return;
        }
    }
}

void UAudioSubsystem::stopVoice(AActor* speaker){
    const int32 index = findVoiceBySpeaker(speaker);
    if(index != INDEX_NONE){
        endVoice(index, E_VoiceEndResult::Interrupted);
    }
}

void UAudioSubsystem::stopAllVoices(){
    for(int32 index = activeVoices.Num() - 1; index >= 0; index--){
        endVoice(index, E_VoiceEndResult::Interrupted);
    }
}

// The Voice Duck: one counter of active Dialogue and Combat voices. 0 to 1 pushes the mix. 1 to 0 pops it after
// tuning->mixReleaseDelaySeconds, and a new voice inside the delay cancels the timer and keeps the same duck, so the
// mix does not flutter between two lines (Index A87).
void UAudioSubsystem::changeDuckCount(int32 delta){
    UGameInstance* gameInstance = GetGameInstance();
    if(gameInstance == nullptr){
        return;
    }
    FTimerManager& timers = gameInstance->GetTimerManager();
    duckVoiceCount = FMath::Max(0, duckVoiceCount + delta);
    if(delta > 0){
        timers.ClearTimer(duckReleaseTimer);
        if(!duckHandle.isValid()){
            duckHandle = pushMix(T_Audio_Mix_VoiceDuck, TEXT("Voice"));
        }
    }else if(duckVoiceCount == 0){
        const float delay = tuning != nullptr ? tuning->mixReleaseDelaySeconds : 0.0f;
        if(delay <= 0.0f){
            releaseDuck();
        }else{
            timers.SetTimer(duckReleaseTimer, FTimerDelegate::CreateUObject(this, &UAudioSubsystem::releaseDuck), delay, false);
        }
    }
}

void UAudioSubsystem::releaseDuck(){
    if(duckVoiceCount > 0){
        return;
    }
    popMix(duckHandle);
    duckHandle = FS_SoundHandle();
}

void UAudioSubsystem::getVoiceInfo(TArray<FS_VoiceInfo>& out) const{
    out.Reset();
    const double now = FPlatformTime::Seconds();
    const FVector listenerLocation = getListenerLocation();
    const float hearing = tuning != nullptr ? tuning->hearingDistance : 0.0f;

    // The voice that would be dropped if one more arrived: chooseVoiceToDrop over the voices in range.
    TArray<FS_VoiceCandidate> candidates;
    TArray<int32> voiceIndices;
    for(int32 index = 0; index < activeVoices.Num(); index++){
        const AActor* actor = activeVoices[index].speaker.Get();
        const float distance = actor != nullptr ? static_cast<float>(FVector::Dist(actor->GetActorLocation(), listenerLocation)) : 0.0f;
        if(distance <= hearing){
            FS_VoiceCandidate candidate;
            candidate.priority = activeVoices[index].priority;
            candidate.distance = distance;
            candidate.startTime = activeVoices[index].startTime;
            candidates.Add(candidate);
            voiceIndices.Add(index);
        }
    }
    const int32 droppedCandidate = chooseVoiceToDrop(candidates);
    const int32 droppedVoice = droppedCandidate != INDEX_NONE ? voiceIndices[droppedCandidate] : INDEX_NONE;

    for(int32 index = 0; index < activeVoices.Num(); index++){
        const FS_ActiveVoice& voice = activeVoices[index];
        FS_VoiceInfo info;
        info.speakerName = voice.speaker.IsValid() ? voice.speaker->GetFName() : NAME_None;
        info.voiceTag = voice.voiceTag;
        info.priority = voice.priority;
        info.secondsPlaying = now - voice.startTime;
        info.durationSeconds = voice.durationSeconds;
        info.wouldBeDropped = index == droppedVoice;
        out.Add(info);
    }
}
