#include "AudioFramework/AudioSubsystem.h"

#include "AudioFramework/AudioListenerComponent.h"
#include "AudioFramework/AudioValidation.h"
#include "AudioFramework/AudioZone.h"
#include "AudioFramework/DA_AmbienceBed.h"
#include "AudioFramework/DA_AudioMix.h"
#include "AudioFramework/DA_AudioTuning.h"
#include "AudioFramework/DA_SoundDefinition.h"
#include "AudioFramework/DA_SurfaceMap.h"
#include "AudioFramework/DA_VoicePool.h"
#include "AudioFramework/MusicDirector.h"
#include "AudioFramework/02Tags/T_AudioFramework.h"

#include "CinematicFramework/DA_CinematicScene.h"
#include "CinematicFramework/01Structs/S_CinematicFramework.h"
#include "CinematicFramework/02Tags/T_CinematicFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CraftingFramework/01Structs/S_CraftingFramework.h"
#include "CraftingFramework/02Tags/T_CraftingFramework.h"
#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"
#include "GameFlowSaveSlotFramework/02Tags/T_GameFlowSaveSlotFramework.h"
#include "InteractionFrameworkExtension/01Structs/S_InteractionFrameworkExtension.h"
#include "InteractionFrameworkExtension/02Tags/T_InteractionFrameworkExtension.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "LoadingScreenFramework/01Structs/S_LoadingScreenFramework.h"
#include "LoadingScreenFramework/02Tags/T_LoadingScreenFramework.h"
#include "ProgressionFramework/01Structs/S_ProgressionFramework.h"
#include "ProgressionFramework/02Tags/T_ProgressionFramework.h"
#include "TimeFramework/01Structs/S_TimeFramework.h"
#include "TimeFramework/02Tags/T_TimeFramework.h"
#include "UIHUDSettingsFramework/AwakenGameUserSettings.h"
#include "UIHUDSettingsFramework/00Enums/E_UIHUDSettingsFramework.h"
#include "UIHUDSettingsFramework/01Structs/S_UIHUDSettingsFramework.h"
#include "UIHUDSettingsFramework/02Tags/T_UIHUDSettingsFramework.h"
#include "WeatherFramework/01Structs/S_WeatherFramework.h"
#include "WeatherFramework/02Tags/T_WeatherFramework.h"

#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundConcurrency.h"
#include "Sound/SoundMix.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY(LogAwakenAudio);

// ---------------------------------------------------------------------------------------------------------------
// Lifecycle (Step 6)
// ---------------------------------------------------------------------------------------------------------------

UAudioSubsystem* UAudioSubsystem::get(const UObject* worldContext){
    const UWorld* world = GEngine != nullptr ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UAudioSubsystem>() : nullptr;
}

bool UAudioSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    // Doc R09 2: never on a dedicated server, and not in a commandlet (cooking, data validation).
    if(IsRunningDedicatedServer() || IsRunningCommandlet()){
        return false;
    }
    // A dedicated-server session inside the editor is not a dedicated-server process, so ask the game instance as well.
    const UGameInstance* gameInstance = Cast<UGameInstance>(outer);
    return gameInstance == nullptr || !gameInstance->IsDedicatedServerInstance();
}

void UAudioSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    collection.InitializeDependency<UGameplayMessageSubsystem>();
    collection.InitializeDependency<UGameFlowSubsystem>();

    // The tuning asset is read through a const pointer everywhere else. The subsystem keeps it alive with a hard pointer.
    tuning = const_cast<UDA_AudioTuning*>(UDA_AudioTuning::get());
    if(tuning == nullptr){
        UE_LOG(LogAwakenAudio, Warning, TEXT("[%s] No tuning asset: set Project Settings, Awaken Audio"), *roleName());
    }

    loadTables();
    startPreload();
    registerListeners();
    bindWorldHooks();
    if(UGameFlowSubsystem* gameFlow = GetGameInstance()->GetSubsystem<UGameFlowSubsystem>()){
        gameFlow->onStateChanged.AddDynamic(this, &UAudioSubsystem::onGameFlowStateChanged);
    }

    // The director is a plain object owned by this subsystem (Step 13).
    musicDirector = NewObject<UMusicDirector>(this);
    musicDirector->init(this);

    // From Initialize, once the mix asset can load. With no world yet this only sets isUserVolumesPending.
    applyUserVolumes();
}

void UAudioSubsystem::Deinitialize(){
    if(musicDirector != nullptr){
        musicDirector->shutdown();
    }
    stopForSource(FGameplayTag());   // an empty tag stops everything (see stopForSource)
    cancelPendingThunder();
    if(UGameInstance* gameInstance = GetGameInstance()){
        FTimerManager& timers = gameInstance->GetTimerManager();
        timers.ClearTimer(coverGateTimer);
        timers.ClearTimer(duckReleaseTimer);
    }
    releaseAllMixes();
    unregisterListeners();
    unbindWorldHooks();
    if(UGameInstance* gameInstance = GetGameInstance()){
        if(UGameFlowSubsystem* gameFlow = gameInstance->GetSubsystem<UGameFlowSubsystem>()){
            gameFlow->onStateChanged.RemoveDynamic(this, &UAudioSubsystem::onGameFlowStateChanged);
        }
    }
    Super::Deinitialize();
}

FString UAudioSubsystem::roleName() const{
    const UWorld* world = getAudioWorld();
    if(world == nullptr){
        return TEXT("Offline");
    }
    switch(world->GetNetMode()){
        case NM_Client:
            return TEXT("Client");
        case NM_Standalone:
            return TEXT("Offline");
        default:
            return TEXT("Host");
    }
}

UWorld* UAudioSubsystem::getAudioWorld() const{
    const UGameInstance* gameInstance = GetGameInstance();
    return gameInstance != nullptr ? gameInstance->GetWorld() : nullptr;
}

const UDA_AudioTuning* UAudioSubsystem::getTuning() const{
    return tuning;
}

UGameplayMessageSubsystem* UAudioSubsystem::getMessages() const{
    UGameInstance* gameInstance = GetGameInstance();
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
}

void UAudioSubsystem::loadTables(){
    mappingTable = tuning != nullptr ? tuning->mappingTable.LoadSynchronous() : nullptr;
    footstepTable = tuning != nullptr ? tuning->footstepTable.LoadSynchronous() : nullptr;
    surfaceMapAsset = tuning != nullptr ? tuning->surfaceMap.LoadSynchronous() : nullptr;
    rebuildMappingIndex();
}

void UAudioSubsystem::rebuildMappingIndex(){
    mappingByChannel.Reset();
    rowPlayTimes.Reset();
    footstepRows.Reset();

    if(mappingTable != nullptr){
        mappingTable->ForeachRow<FS_AudioMappingRow>(TEXT("UAudioSubsystem::rebuildMappingIndex"), [this](const FName& rowName, const FS_AudioMappingRow& row){
            if(row.sourceMessageTag.IsValid()){
                mappingByChannel.Add(row.sourceMessageTag, &row);
            }
        });
    }
    if(footstepTable != nullptr){
        footstepTable->ForeachRow<FS_FootstepRow>(TEXT("UAudioSubsystem::rebuildMappingIndex"), [this](const FName& rowName, const FS_FootstepRow& row){
            const TPair<FGameplayTag, FGameplayTag> key(row.stateTag, row.surfaceTag);
            if(footstepRows.Contains(key)){
                UE_LOG(LogAwakenAudio, Warning, TEXT("[%s] DT_Footsteps row %s repeats %s on %s and is ignored"), *roleName(), *rowName.ToString(),
                    *row.stateTag.ToString(), *row.surfaceTag.ToString());
                return;
            }
            footstepRows.Add(key, &row);
        });
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Preload and asset loading (Step 6)
// ---------------------------------------------------------------------------------------------------------------

void UAudioSubsystem::requestAssetLoad(const FSoftObjectPath& path){
    if(!path.IsValid() || assetLoadHandles.Contains(path)){
        return;   // already asked: the handle keeps the asset in memory once it has loaded
    }
    assetLoadHandles.Add(path, UAssetManager::GetStreamableManager().RequestAsyncLoad(path));
}

void UAudioSubsystem::startPreload(){
    if(!UAssetManager::IsInitialized()){
        return;
    }
    TArray<FPrimaryAssetId> ids;
    UAssetManager::Get().GetPrimaryAssetIdList(UDA_SoundDefinition::getAssetType(), ids);
    if(ids.Num() == 0){
        return;
    }
    // The preload flag is inside the definition, so the definitions load first (small assets with soft pointers only),
    // and onDefinitionsPreloaded then requests the sounds of the flagged ones. Nothing here blocks start-up.
    TSharedPtr<FStreamableHandle> handle = UAssetManager::Get().LoadPrimaryAssets(ids, TArray<FName>(),
        FStreamableDelegate::CreateUObject(this, &UAudioSubsystem::onDefinitionsPreloaded));
    if(handle.IsValid()){
        preloadHandles.Add(handle);
    }
}

void UAudioSubsystem::onDefinitionsPreloaded(){
    TArray<FPrimaryAssetId> ids;
    UAssetManager::Get().GetPrimaryAssetIdList(UDA_SoundDefinition::getAssetType(), ids);
    TArray<FSoftObjectPath> paths;
    for(const FPrimaryAssetId& id : ids){
        const UDA_SoundDefinition* definition = UAssetManager::Get().GetPrimaryAssetObject<UDA_SoundDefinition>(id);
        if(definition == nullptr || !definition->preload){
            continue;
        }
        for(const TSoftObjectPtr<USoundBase>& sound : definition->sounds){
            paths.AddUnique(sound.ToSoftObjectPath());
        }
        if(!definition->attenuation.IsNull()){
            paths.AddUnique(definition->attenuation.ToSoftObjectPath());
        }
        if(!definition->concurrency.IsNull()){
            paths.AddUnique(definition->concurrency.ToSoftObjectPath());
        }
    }
    if(paths.Num() > 0){
        TSharedPtr<FStreamableHandle> handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(paths);
        if(handle.IsValid()){
            preloadHandles.Add(handle);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
// The request path (Step 6)
// ---------------------------------------------------------------------------------------------------------------

const UDA_SoundDefinition* UAudioSubsystem::resolveDefinition(const FGameplayTag& soundTag, FGameplayTag& failReason){
    if(const TObjectPtr<UDA_SoundDefinition>* cached = definitionCache.Find(soundTag)){
        return cached->Get();
    }
    if(!soundTag.IsValid() || !UAssetManager::IsInitialized()){
        failReason = T_Audio_FailReason_UnregisteredSoundTag;
        return nullptr;
    }
    const FSoftObjectPath path = UAssetManager::Get().GetPrimaryAssetPath(UDA_SoundDefinition::makeAssetId(soundTag));
    if(!path.IsValid()){
        failReason = T_Audio_FailReason_UnregisteredSoundTag;
        return nullptr;
    }
    UDA_SoundDefinition* definition = Cast<UDA_SoundDefinition>(path.TryLoad());
    if(definition == nullptr || definition->sounds.Num() == 0){
        failReason = T_Audio_FailReason_SoundAssetUnresolved;
        return nullptr;
    }
    definitionCache.Add(soundTag, definition);
    return definition;
}

bool UAudioSubsystem::isOnCooldown(const UDA_SoundDefinition& definition){
    if(definition.cooldownSeconds <= 0.0f){
        return false;
    }
    const double* last = lastPlayedTime.Find(definition.soundTag);
    return last != nullptr && (FPlatformTime::Seconds() - *last) < static_cast<double>(definition.cooldownSeconds);
}

USoundBase* UAudioSubsystem::pickSound(const UDA_SoundDefinition& definition){
    // Get() on a soft pointer is null until the asset is in memory, so a sound is used only when the sound, its
    // attenuation and its concurrency group are all loaded. Without this a sound could play with no concurrency group.
    const bool isAttenuationReady = definition.attenuation.IsNull() || definition.attenuation.IsValid();
    const bool isConcurrencyReady = definition.concurrency.IsNull() || definition.concurrency.IsValid();

    TArray<int32> loaded;
    for(int32 index = 0; index < definition.sounds.Num(); index++){
        if(definition.sounds[index].IsValid()){
            loaded.Add(index);
        }
    }

    if(!isAttenuationReady || !isConcurrencyReady || loaded.Num() < definition.sounds.Num()){
        for(const TSoftObjectPtr<USoundBase>& sound : definition.sounds){
            requestAssetLoad(sound.ToSoftObjectPath());
        }
        requestAssetLoad(definition.attenuation.ToSoftObjectPath());
        requestAssetLoad(definition.concurrency.ToSoftObjectPath());
    }
    if(!isAttenuationReady || !isConcurrencyReady || loaded.Num() == 0){
        return nullptr;   // skipped, never waited for (Doc R09 3.1)
    }

    int32 choice = loaded[0];
    if(loaded.Num() > 1){
        TArray<int32> candidates = loaded;
        if(const int32* last = lastPickedIndex.Find(definition.soundTag)){
            candidates.Remove(*last);
        }
        choice = candidates[FMath::RandRange(0, candidates.Num() - 1)];
    }
    lastPickedIndex.Add(definition.soundTag, choice);
    return definition.sounds[choice].Get();
}

void UAudioSubsystem::rememberSound(int32 id, UAudioComponent* component, const FGameplayTag& sourceTag, const FGameplayTag& soundTag){
    FS_ActiveSound entry;
    entry.id = id;
    entry.soundTag = soundTag;
    entry.sourceTag = sourceTag;
    entry.component = component;
    activeSounds.Add(id, entry);
    component->OnAudioFinishedNative.AddUObject(this, &UAudioSubsystem::onAudioFinished);
}

void UAudioSubsystem::onAudioFinished(UAudioComponent* component){
    for(auto it = activeSounds.CreateIterator(); it; ++it){
        if(it->Value.component.Get() == component){
            it.RemoveCurrent();
        }
    }
}

FS_AudioResult UAudioSubsystem::startSound(const FGameplayTag& soundTag, const FGameplayTag& sourceTag, float magnitude,
    TFunctionRef<UAudioComponent*(USoundBase*, float, float, USoundAttenuation*, USoundConcurrency*)> spawn){
#if !UE_BUILD_SHIPPING
    ++devRequestCount;
#endif
    FS_AudioResult result;
    // 1. No output device: an invalid handle at once, and not an error (Doc R09 3.3).
    if(GEngine == nullptr || GEngine->GetMainAudioDeviceRaw() == nullptr){
        return result;
    }
    // 1b. The loading-cover gate (Step 14, item 6): a quiet skip for every source that is not exempt.
    if(isCoverGateActive && !isCoverExempt(sourceTag)){
        return result;
    }
    // 2. The tag must have a definition.
    const UDA_SoundDefinition* definition = resolveDefinition(soundTag, result.failReason);
    if(definition == nullptr){
        UE_LOG(LogAwakenAudio, Warning, TEXT("[%s] startSound refused %s: %s"), *roleName(), *soundTag.ToString(), *result.failReason.ToString());
        return result;
    }
    // 3. Cooldown: a quiet skip, not an error.
    if(isOnCooldown(*definition)){
        UE_LOG(LogAwakenAudio, VeryVerbose, TEXT("[%s] %s is on cooldown"), *roleName(), *soundTag.ToString());
        return result;
    }
    // 4. The sound, its attenuation and its concurrency group must be loaded (pickSound).
    USoundBase* sound = pickSound(*definition);
    if(sound == nullptr){
        result.failReason = T_Audio_FailReason_SoundAssetUnresolved;
        UE_LOG(LogAwakenAudio, Log, TEXT("[%s] startSound skipped %s: the asset is not loaded yet, it was requested"), *roleName(), *soundTag.ToString());
        return result;
    }
    float volume = static_cast<float>(FMath::FRandRange(definition->volumeRange.X, definition->volumeRange.Y));
    float pitch = static_cast<float>(FMath::FRandRange(definition->pitchRange.X, definition->pitchRange.Y));
    if(definition->magnitudeUse != E_AudioMagnitudeUse::None){
        const float mapped = static_cast<float>(FMath::Lerp(definition->magnitudeOutput.X, definition->magnitudeOutput.Y, static_cast<double>(FMath::Clamp(magnitude, 0.0f, 1.0f))));
        if(definition->magnitudeUse == E_AudioMagnitudeUse::Volume){
            volume *= mapped;
        }else{
            pitch *= mapped;
        }
    }
    // 5. Spawn. The engine's concurrency group may refuse it, and then spawn returns null. The engine also returns
    // null for a sound that is too far away to be heard, which is common, so this is logged at Log and not at Warning.
    UAudioComponent* component = spawn(sound, volume, pitch, definition->attenuation.Get(), definition->concurrency.Get());
    if(component == nullptr){
        result.failReason = T_Audio_FailReason_ConcurrencyLimitReached;
        UE_LOG(LogAwakenAudio, Verbose, TEXT("[%s] startSound refused %s: %s (or out of earshot)"), *roleName(), *soundTag.ToString(), *result.failReason.ToString());   // FIX-20: common, never at Log
        return result;
    }
    // 6. State changes last.
    result.handle.id = nextHandleId++;
    result.handle.component = component;
    lastPlayedTime.Add(soundTag, FPlatformTime::Seconds());
    rememberSound(result.handle.id, component, sourceTag, soundTag);
    UE_LOG(LogAwakenAudio, Verbose, TEXT("[%s] started %s (source %s)"), *roleName(), *soundTag.ToString(), *sourceTag.ToString());
    return result;
}

FS_AudioResult UAudioSubsystem::playSoundAtLocation(FGameplayTag soundTag, FVector location, FGameplayTag sourceTag, float magnitude){
    UWorld* world = getAudioWorld();
    if(world == nullptr){
        return FS_AudioResult();   // boot or shutdown: nothing to play in
    }
    return startSound(soundTag, sourceTag, magnitude, [world, location](USoundBase* sound, float volume, float pitch, USoundAttenuation* attenuation, USoundConcurrency* concurrency){
        return UGameplayStatics::SpawnSoundAtLocation(world, sound, location, FRotator::ZeroRotator, volume, pitch, 0.0f, attenuation, concurrency, true);
    });
}

FS_AudioResult UAudioSubsystem::playSoundAttached(FGameplayTag soundTag, AActor* actor, FName socket, FGameplayTag sourceTag, float magnitude){
    UWorld* world = getAudioWorld();
    if(world == nullptr){
        return FS_AudioResult();
    }
    if(actor == nullptr){
        UE_LOG(LogAwakenAudio, Verbose, TEXT("[%s] playSoundAttached %s: no actor"), *roleName(), *soundTag.ToString());
        return FS_AudioResult();
    }
    USceneComponent* root = actor->GetRootComponent();
    if(root == nullptr){
        return playSoundAtLocation(soundTag, actor->GetActorLocation(), sourceTag, magnitude);
    }
    return startSound(soundTag, sourceTag, magnitude, [root, socket](USoundBase* sound, float volume, float pitch, USoundAttenuation* attenuation, USoundConcurrency* concurrency){
        return UGameplayStatics::SpawnSoundAttached(sound, root, socket, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, false, volume, pitch, 0.0f, attenuation, concurrency, true);
    });
}

FS_AudioResult UAudioSubsystem::play2D(FGameplayTag soundTag, FGameplayTag sourceTag){
    UWorld* world = getAudioWorld();
    if(world == nullptr){
        return FS_AudioResult();
    }
    return startSound(soundTag, sourceTag, 0.0f, [world](USoundBase* sound, float volume, float pitch, USoundAttenuation* attenuation, USoundConcurrency* concurrency){
        return UGameplayStatics::SpawnSound2D(world, sound, volume, pitch, 0.0f, concurrency, false, true);
    });
}

void UAudioSubsystem::stopSound(const FS_SoundHandle& handle){
    FS_ActiveSound* entry = activeSounds.Find(handle.id);
    if(entry == nullptr){
        return;   // already finished: a quiet no-op
    }
    if(UAudioComponent* component = entry->component.Get()){
        component->OnAudioFinishedNative.RemoveAll(this);
        component->Stop();
    }
    activeSounds.Remove(handle.id);
}

void UAudioSubsystem::stopForSource(FGameplayTag sourceTag){
    const bool isStopAll = !sourceTag.IsValid();
    TArray<int32> ids;
    for(const TPair<int32, FS_ActiveSound>& pair : activeSounds){
        if(isStopAll || pair.Value.sourceTag.MatchesTagExact(sourceTag)){
            ids.Add(pair.Key);
        }
    }
    for(const int32 id : ids){
        FS_SoundHandle handle;
        handle.id = id;
        stopSound(handle);
    }
    // Voices, beds and the music are not entries of activeSounds. Their sources stop them too.
    if(isStopAll || sourceTag.MatchesTagExact(T_Audio_Source_Voice)){
        stopAllVoices();
    }
    if(isStopAll || sourceTag.MatchesTagExact(T_Audio_Source_Ambience)){
        stopAllBeds();
    }
    if(isStopAll || sourceTag.MatchesTagExact(T_Audio_Source_Music)){
        if(musicDirector != nullptr){
            musicDirector->requestSilence();
        }
    }
}

bool UAudioSubsystem::isSoundActive(const FS_SoundHandle& handle) const{
    const FS_ActiveSound* entry = activeSounds.Find(handle.id);
    if(entry == nullptr){
        return false;
    }
    const UAudioComponent* component = entry->component.Get();
    return component != nullptr && component->IsPlaying();
}

// ---------------------------------------------------------------------------------------------------------------
// The mix stack (Step 7)
// ---------------------------------------------------------------------------------------------------------------

bool UAudioSubsystem::outranks(int32 priorityA, int64 orderA, int32 priorityB, int64 orderB){
    if(priorityA != priorityB){
        return priorityA > priorityB;
    }
    return orderA > orderB;
}

const UDA_AudioMix* UAudioSubsystem::resolveMix(const FGameplayTag& mixTag){
    if(const TObjectPtr<UDA_AudioMix>* cached = mixCache.Find(mixTag)){
        return cached->Get();
    }
    if(!mixTag.IsValid() || !UAssetManager::IsInitialized()){
        return nullptr;
    }
    const FSoftObjectPath path = UAssetManager::Get().GetPrimaryAssetPath(UDA_AudioMix::makeAssetId(mixTag));
    if(!path.IsValid()){
        return nullptr;
    }
    UDA_AudioMix* mix = Cast<UDA_AudioMix>(path.TryLoad());
    if(mix != nullptr){
        mixCache.Add(mixTag, mix);
    }
    return mix;
}

FS_SoundHandle UAudioSubsystem::pushMix(FGameplayTag mixTag, FName pushedBy, float fadeInSeconds){
    const UDA_AudioMix* definition = resolveMix(mixTag);
    if(definition == nullptr){
        UE_LOG(LogAwakenAudio, Warning, TEXT("[%s] pushMix: no mix for %s"), *roleName(), *mixTag.ToString());
        return FS_SoundHandle();
    }
    USoundMix* soundMix = definition->soundMix.LoadSynchronous();   // a mix is small and the player is waiting for the muffle
    if(soundMix == nullptr){
        UE_LOG(LogAwakenAudio, Warning, TEXT("[%s] pushMix: the sound mix of %s did not load"), *roleName(), *mixTag.ToString());
        return FS_SoundHandle();
    }
    return pushMixInternal(mixTag, soundMix, definition->priority, pushedBy, fadeInSeconds);
}

FS_SoundHandle UAudioSubsystem::pushMixInternal(const FGameplayTag& mixTag, USoundMix* soundMix, int32 priority, FName pushedBy, float fadeInSeconds){
    FS_ActiveMix entry;
    entry.id = nextHandleId++;
    entry.mixTag = mixTag;
    entry.priority = priority;
    entry.startOrder = nextMixOrder++;
    entry.soundMix = soundMix;
    entry.pushedBy = pushedBy;
    entry.startTime = FPlatformTime::Seconds();
    entry.fadeInOverride = fadeInSeconds;
    entry.originalFadeIn = soundMix != nullptr ? soundMix->FadeInTime : 0.0f;
    activeMixes.Add(entry);

    FS_SoundHandle handle;
    handle.id = entry.id;
    applyMixes();
    return handle;
}

void UAudioSubsystem::popMix(const FS_SoundHandle& handle){
    TArray<FS_ActiveMix> removed;
    for(int32 index = activeMixes.Num() - 1; index >= 0; index--){
        if(activeMixes[index].id == handle.id){
            removed.Add(activeMixes[index]);
            activeMixes.RemoveAt(index);
        }
    }
    if(removed.Num() > 0){
        applyMixes();
        restoreFadeIn(removed);
    }
}

void UAudioSubsystem::applyMixes(){
    applyMixes(getAudioWorld());
}

// The one place that touches the engine. It pops what is applied and pushes every active mix again from the lowest
// rank to the highest, so the winner goes in last. Three engine behaviours are verified by test (Step 7, "Verify at test time").
void UAudioSubsystem::applyMixes(UWorld* world){
    if(world == nullptr){
        return;   // no world yet (boot): the mix stays in activeMixes, and the world hook calls applyMixes() again
    }
    TArray<FS_ActiveMix> ordered = activeMixes;
    ordered.Sort([](const FS_ActiveMix& left, const FS_ActiveMix& right){
        return outranks(right.priority, right.startOrder, left.priority, left.startOrder);   // lowest rank first
    });
    for(const TWeakObjectPtr<USoundMix>& applied : appliedMixes){
        if(applied.IsValid()){
            UGameplayStatics::PopSoundMixModifier(world, applied.Get());
        }
    }
    appliedMixes.Reset();
    for(const FS_ActiveMix& entry : ordered){
        USoundMix* soundMix = entry.soundMix.Get();
        if(soundMix != nullptr){
            if(entry.fadeInOverride >= 0.0f){
                soundMix->FadeInTime = entry.fadeInOverride;   // the fade of this one push; restoreFadeIn puts the asset value back
            }
            UGameplayStatics::PushSoundMixModifier(world, soundMix);
            appliedMixes.Add(entry.soundMix);
        }
    }
}

void UAudioSubsystem::restoreFadeIn(const TArray<FS_ActiveMix>& removed){
    for(const FS_ActiveMix& entry : removed){
        if(entry.fadeInOverride >= 0.0f && entry.soundMix.IsValid()){
            entry.soundMix->FadeInTime = entry.originalFadeIn;
        }
    }
}

// Release on a world change (Doc R09, amendment of Index A87). All temporary mixes go. The release is immediate here
// and not delayed: a delayed release could fire after the new world's listener had pushed its own Sheltered or Downed
// mix, and the listener pushes a state only once. The Voice Duck keeps its delay (changeDuckCount).
void UAudioSubsystem::releaseAllMixes(){
    cancelPendingThunder();
    if(UGameInstance* gameInstance = GetGameInstance()){
        gameInstance->GetTimerManager().ClearTimer(duckReleaseTimer);
    }
    duckHandle = FS_SoundHandle();
    duckVoiceCount = 0;
    for(FS_ActiveVoice& voice : activeVoices){
        voice.isDucking = false;
    }
    sceneMixHandle = FS_SoundHandle();
    sleepMixHandle = FS_SoundHandle();

    TArray<FS_ActiveMix> removed = activeMixes;
    activeMixes.Reset();
    applyMixes();
    restoreFadeIn(removed);
}

void UAudioSubsystem::bindWorldHooks(){
    // A game world only. The first game world is the menu world, which initialises before the menu is drawn.
    worldInitHandle = FWorldDelegates::OnPostWorldInitialization.AddWeakLambda(this, [this](UWorld* world, const UWorld::InitializationValues initializationValues){
        if(world == nullptr || !world->IsGameWorld()){
            return;
        }
        const UGameInstance* worldInstance = world->GetGameInstance();
        if(worldInstance != nullptr && worldInstance != GetGameInstance()){
            return;
        }
        applyMixes(world);          // mixes pushed before any world existed
        applyUserVolumes(world);    // a new world has no overrides; also clears isUserVolumesPending
    });

    // A safety net for a travel that did not pass through Game Flow (Step 7, Step 14 item 6).
    worldCleanupHandle = FWorldDelegates::OnWorldCleanup.AddWeakLambda(this, [this](UWorld* world, bool isSessionEnded, bool isCleanupResources){
        if(world == nullptr || !world->IsGameWorld() || world->GetGameInstance() != GetGameInstance()){
            return;
        }
        releaseAllMixes();
        stopAllVoices();        // the old world's speakers are going away
        stopAllBeds();          // beds and zones belong to the world that is being cleaned up
        activeZone.Reset();
        openCoverGate();
    });
}

void UAudioSubsystem::unbindWorldHooks(){
    FWorldDelegates::OnPostWorldInitialization.Remove(worldInitHandle);
    FWorldDelegates::OnWorldCleanup.Remove(worldCleanupHandle);
    worldInitHandle.Reset();
    worldCleanupHandle.Reset();
}

// ---------------------------------------------------------------------------------------------------------------
// User volumes (Step 14, item 1)
// ---------------------------------------------------------------------------------------------------------------

void UAudioSubsystem::applyUserVolumes(){
    applyUserVolumes(getAudioWorld());
}

void UAudioSubsystem::setUserVolume(UWorld* world, USoundMix* mix, USoundClass* soundClass, float volume){
    if(soundClass == nullptr){
        return;
    }
    UGameplayStatics::SetSoundMixClassOverride(world, mix, soundClass, FMath::Clamp(volume, 0.0f, 1.0f), 1.0f, 0.0f, true);
}

// This mix is not part of the priority stack of Step 7: it is permanent, under every other mix, and never pops.
void UAudioSubsystem::applyUserVolumes(UWorld* world){
    const UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    if(settings == nullptr || tuning == nullptr){
        return;
    }
    if(world == nullptr){
        isUserVolumesPending = true;   // the OnPostWorldInitialization hook applies them
        return;
    }
    USoundMix* mix = tuning->userVolumesMix.LoadSynchronous();
    if(mix == nullptr){
        UE_LOG(LogAwakenAudio, Warning, TEXT("[%s] applyUserVolumes: userVolumesMix is not set in the tuning asset"), *roleName());
        return;
    }
    if(userMixWorld.Get() != world){
        UGameplayStatics::PushSoundMixModifier(world, mix);   // once per world, so the engine's reference count does not grow
        userMixWorld = world;
    }
    // One class override per slider, set to the new value on the class. Settings values are 0 to 1 (FS_SettingsValueRange default).
    setUserVolume(world, mix, tuning->masterClass.LoadSynchronous(),  settings->getValue(E_SettingsValue::VolumeMaster));
    setUserVolume(world, mix, tuning->musicClass.LoadSynchronous(),   settings->getValue(E_SettingsValue::VolumeMusic));
    setUserVolume(world, mix, tuning->effectsClass.LoadSynchronous(), settings->getValue(E_SettingsValue::VolumeEffects));
    setUserVolume(world, mix, tuning->voiceClass.LoadSynchronous(),   settings->getValue(E_SettingsValue::VolumeVoice));
    setUserVolume(world, mix, tuning->ambientClass.LoadSynchronous(), settings->getValue(E_SettingsValue::VolumeAmbient));
    isUserVolumesPending = false;
}

// ---------------------------------------------------------------------------------------------------------------
// The loading-cover gate (Step 14, item 6)
// ---------------------------------------------------------------------------------------------------------------

bool UAudioSubsystem::isCoverExempt(const FGameplayTag& sourceTag) const{
    if(tuning == nullptr){
        return false;
    }
    for(const FGameplayTag& exempt : tuning->coverExemptSources){
        if(sourceTag.IsValid() && sourceTag.MatchesTag(exempt)){
            return true;
        }
    }
    return false;
}

bool UAudioSubsystem::isCoverBlocking(const FGameplayTag& sourceTag) const{
    return isCoverGateActive && !isCoverExempt(sourceTag);
}

void UAudioSubsystem::openCoverGate(){
    isCoverGateActive = true;
    UGameInstance* gameInstance = GetGameInstance();
    if(gameInstance == nullptr){
        return;
    }
    const float timeout = tuning != nullptr ? tuning->coverGateTimeoutSeconds : 30.0f;
    gameInstance->GetTimerManager().SetTimer(coverGateTimer, FTimerDelegate::CreateUObject(this, &UAudioSubsystem::onCoverGateTimeout), timeout, false);
}

void UAudioSubsystem::closeCoverGate(const TCHAR* reason){
    if(!isCoverGateActive){
        return;
    }
    isCoverGateActive = false;
    if(UGameInstance* gameInstance = GetGameInstance()){
        gameInstance->GetTimerManager().ClearTimer(coverGateTimer);
    }
    UE_LOG(LogAwakenAudio, Log, TEXT("[%s] cover gate closed: %s"), *roleName(), reason);
}

void UAudioSubsystem::onCoverGateTimeout(){
    // A world change that never showed a cover must not leave the game mute without a trace.
    UE_LOG(LogAwakenAudio, Warning, TEXT("[%s] cover gate timed out: Loading.Finished never came, world sounds are on again"), *roleName());
    closeCoverGate(TEXT("timeout"));
}

// ---------------------------------------------------------------------------------------------------------------
// Message adapters (Steps 8, 12, 14)
// ---------------------------------------------------------------------------------------------------------------

void UAudioSubsystem::registerListeners(){
    UGameplayMessageSubsystem* router = getMessages();
    if(router == nullptr){
        return;
    }
    // Step 8
    listenerHandles.Add(router->RegisterListener(T_Cosmetic_Received.GetTag(), this, &UAudioSubsystem::onCosmeticReceived));
    // Combat.WeaponBroke is not listened to: the cosmetic event already reaches the owner (Step 8, table).
    listenerHandles.Add(router->RegisterListener(T_Hotbar_Changed.GetTag(), this, &UAudioSubsystem::onHotbarChanged));
    listenerHandles.Add(router->RegisterListener(T_Crafting_ItemCrafted.GetTag(), this, &UAudioSubsystem::onItemCrafted));
    listenerHandles.Add(router->RegisterListener(T_Progression_UnlockGranted.GetTag(), this, &UAudioSubsystem::onUnlockGranted));
    listenerHandles.Add(router->RegisterListener(T_Interaction_ToggleStateChanged.GetTag(), this, &UAudioSubsystem::onToggleStateChanged));
    // Step 12
    listenerHandles.Add(router->RegisterListener(T_Environment_LightningFlash.GetTag(), this, &UAudioSubsystem::onLightningFlash));
    listenerHandles.Add(router->RegisterListener(T_Weather_Changed.GetTag(), this, &UAudioSubsystem::onWeatherChanged));
    listenerHandles.Add(router->RegisterListener(T_Time_PhaseChanged.GetTag(), this, &UAudioSubsystem::onPhaseChanged));
    listenerHandles.Add(router->RegisterListener(T_Time_SeasonChanged.GetTag(), this, &UAudioSubsystem::onSeasonChanged));
    // Step 14
    listenerHandles.Add(router->RegisterListener(T_Settings_Changed.GetTag(), this, &UAudioSubsystem::onSettingsChanged));
    listenerHandles.Add(router->RegisterListener(T_GameFlow_LoadStarted.GetTag(), this, &UAudioSubsystem::onGameFlowLoadStarted));
    listenerHandles.Add(router->RegisterListener(T_GameFlow_ReadyForGameplay.GetTag(), this, &UAudioSubsystem::onGameFlowReady));
    // GameFlow.WorldRestored: nothing in Audio. The saved game stores no audio state (Doc R09 3.12).
    listenerHandles.Add(router->RegisterListener(T_Cinematic_SceneStarted.GetTag(), this, &UAudioSubsystem::onSceneStarted));
    listenerHandles.Add(router->RegisterListener(T_Cinematic_SceneEnded.GetTag(), this, &UAudioSubsystem::onSceneEnded));
    listenerHandles.Add(router->RegisterListener(T_Time_SkipStarted.GetTag(), this, &UAudioSubsystem::onTimeSkipStarted));
    listenerHandles.Add(router->RegisterListener(T_Time_SkipEnded.GetTag(), this, &UAudioSubsystem::onTimeSkipEnded));
    listenerHandles.Add(router->RegisterListener(T_Loading_Finished.GetTag(), this, &UAudioSubsystem::onLoadingFinished));
    listenerHandles.Add(router->RegisterListener(T_Loading_Failed.GetTag(), this, &UAudioSubsystem::onLoadingFailed));
    // Pause (Audio.Mix.Pause) has no adapter: B17 raises no pause message yet (Step 14, item 3).
}

void UAudioSubsystem::unregisterListeners(){
    for(FGameplayMessageListenerHandle& handle : listenerHandles){
        handle.Unregister();
    }
    listenerHandles.Reset();
}

bool UAudioSubsystem::isLocalPlayerState(const APlayerState* player) const{
    const APlayerController* controller = player != nullptr ? player->GetPlayerController() : nullptr;
    return controller != nullptr && controller->IsLocalController();
}

bool UAudioSubsystem::isLocalPawn(const AActor* actor) const{
    const APawn* pawn = Cast<APawn>(actor);
    return pawn != nullptr && pawn->IsLocallyControlled();
}

void UAudioSubsystem::onCosmeticReceived(FGameplayTag channel, const FS_CosmeticEvent& event){
    FS_AudioMessageContext context;
    context.channel = channel;
    context.payloadTag = event.eventTag;
    context.hasLocation = true;
    context.location = event.location;
    context.magnitude = event.magnitude;
    const UWorld* world = getAudioWorld();
    const UCosmeticEventSubsystem* cosmetic = world != nullptr ? world->GetSubsystem<UCosmeticEventSubsystem>() : nullptr;
    if(cosmetic != nullptr){
        context.instigator = cosmetic->findInstigatorActor(event);   // null when not loaded here: playRow falls back to the location (B21 A.5)
    }
    handleContext(context);
}

void UAudioSubsystem::onHotbarChanged(FGameplayTag channel, const FS_HotbarChangedMessage& message){
    if(!isLocalPlayerState(message.player)){
        return;   // another player's equip is heard through that player's own animation, not here
    }
    FS_AudioMessageContext context;
    context.channel = channel;
    context.value = static_cast<float>(message.slotIndex);
    handleContext(context);
}

void UAudioSubsystem::onItemCrafted(FGameplayTag channel, const FS_CraftingItemCraftedMessage& message){
    const APawn* crafter = Cast<APawn>(message.crafter.Get());
    if(crafter == nullptr || !crafter->IsLocallyControlled()){
        return;   // others hear a craft through Cosmetic.Event.Craft.*
    }
    FS_AudioMessageContext context;
    context.channel = channel;
    context.value = static_cast<float>(message.outputQuantity);
    context.instigator = message.crafter.Get();
    handleContext(context);
}

// A new unlock is a stinger, and stingers belong to the music director, so this adapter does not use the mapping table.
void UAudioSubsystem::onUnlockGranted(FGameplayTag channel, const FS_ProgressionUnlockMessage& message){
    if(musicDirector != nullptr){
        musicDirector->playStinger(T_Audio_Music_Stinger_Unlock);
    }
}

// Interaction.GrabBegun and GrabEnded are raised on the server only (S_InteractionFrameworkExtension.h, Doc02 19.2),
// so a client would never hear them: they have no adapter and the data check refuses rows for them.
// The toggle is local on every machine. value is 1 for the active state and 0 for the other, so a row can pick
// "open" or "close"; magnitude carries the same number for a sound that wants it.
void UAudioSubsystem::onToggleStateChanged(FGameplayTag channel, const FS_InteractionToggleMessage& message){
    FS_AudioMessageContext context;
    context.channel = channel;
    context.value = message.newState ? 1.0f : 0.0f;
    context.magnitude = context.value;
    context.instigator = message.object.Get();
    handleContext(context);
}

void UAudioSubsystem::handleContext(const FS_AudioMessageContext& context){
    TArray<const FS_AudioMappingRow*> rows;
    mappingByChannel.MultiFind(context.channel, rows);
    for(const FS_AudioMappingRow* row : rows){
        if(!doesRowMatch(*row, context) || isRowLimited(*row)){
            continue;
        }
        playRow(*row, context);
    }
}

bool UAudioSubsystem::doesRowMatch(const FS_AudioMappingRow& row, const FS_AudioMessageContext& context) const{
    if(row.payloadTag.IsValid() && !context.payloadTag.MatchesTag(row.payloadTag)){
        return false;
    }
    return context.value >= row.minValue && context.value <= row.maxValue;
}

bool UAudioSubsystem::isRowLimited(const FS_AudioMappingRow& row){
    if(row.maxPerSecond <= 0){
        return false;
    }
    TArray<double>& times = rowPlayTimes.FindOrAdd(&row);
    const double now = FPlatformTime::Seconds();
    times.RemoveAll([now](const double time){
        return now - time > 1.0;
    });
    if(times.Num() >= row.maxPerSecond){
        return true;
    }
    times.Add(now);
    return false;
}

void UAudioSubsystem::playRow(const FS_AudioMappingRow& row, const FS_AudioMessageContext& context){
    AActor* instigator = context.instigator.Get();
    if(row.space == E_AudioSpace::TwoD){
        play2D(row.soundTag, row.sourceTag);
    }else if(row.space == E_AudioSpace::AttachedToInstigator && instigator != nullptr){
        playSoundAttached(row.soundTag, instigator, NAME_None, row.sourceTag, context.magnitude);
    }else if(context.hasLocation){
        playSoundAtLocation(row.soundTag, context.location, row.sourceTag, context.magnitude);
    }else if(instigator != nullptr){
        playSoundAtLocation(row.soundTag, instigator->GetActorLocation(), row.sourceTag, context.magnitude);
    }else{
        UE_LOG(LogAwakenAudio, Verbose, TEXT("[%s] No place to play %s for %s"), *roleName(), *row.soundTag.ToString(), *context.channel.ToString());
    }
}

void UAudioSubsystem::onSettingsChanged(FGameplayTag channel, const FS_SettingsChangedMessage& message){
    // The message has an empty payload, so all five values are read each time, like UDisplayGradeSubsystem does.
    applyUserVolumes();
}

void UAudioSubsystem::onGameFlowLoadStarted(FGameplayTag channel, const FS_GameFlowLoadStartedMessage& message){
    releaseAllMixes();       // the world is going away (also cancels pending thunder)
    stopAllVoices();         // Ended with Interrupted
    stopAllBeds();           // beds belong to the old world; the new one starts its own
    activeZone.Reset();
    openCoverGate();
    if(musicDirector != nullptr){
        musicDirector->onLoadStarted();   // crossfades to Menu music while the world loads
    }
}

void UAudioSubsystem::onGameFlowReady(FGameplayTag channel, const FS_GameFlowEmptyMessage& message){
    if(musicDirector != nullptr){
        musicDirector->onWorldReady();    // the director leaves Menu
    }
    applyUserVolumes();                   // a new world has no overrides
    syncAmbienceFromWorld();
    // The listener component of the new controller re-pushes its own mixes by its first sample.
}

// Quit to the main menu and the guest's leave pass through Loading with no cover and no GameFlow.LoadStarted. When the menu
// is ready the gate is opened and the director goes to Menu music, so the menu is not mute for coverGateTimeoutSeconds.
void UAudioSubsystem::onGameFlowStateChanged(E_GameFlowState oldState, E_GameFlowState newState){
    if(newState != E_GameFlowState::MainMenu){
        return;
    }
    closeCoverGate(TEXT("GameFlow state MainMenu"));
    if(musicDirector != nullptr){
        musicDirector->onLoadStarted();   // Menu music: no scene, not in a world
    }
}

void UAudioSubsystem::onLoadingFinished(FGameplayTag channel, const FS_LoadingMessage& message){
    closeCoverGate(TEXT("Loading.Finished"));
}

void UAudioSubsystem::onLoadingFailed(FGameplayTag channel, const FS_LoadingMessage& message){
    closeCoverGate(TEXT("Loading.Failed"));
}

void UAudioSubsystem::onSceneStarted(FGameplayTag channel, const FS_CinematicSceneMessage& message){
    // The message is sent on the server and the clients. It counts here only for the local player, or when the local pawn is in the scene.
    bool isForLocalPlayer = isLocalPlayerState(message.player);
    for(const TObjectPtr<AActor>& actor : message.actors){
        isForLocalPlayer = isForLocalPlayer || isLocalPawn(actor);
    }
    if(!isForLocalPlayer){
        return;
    }
    if(sceneMixHandle.isValid()){
        popMix(sceneMixHandle);
    }
    sceneMixHandle = pushMix(T_Audio_Mix_Scene, TEXT("Cinematic"));

    // The message carries a tag, not the asset: look the scene up for its music state tag.
    FGameplayTag musicStateTag;
    if(UAssetManager::IsInitialized()){
        const FSoftObjectPath path = UAssetManager::Get().GetPrimaryAssetPath(UDA_CinematicScene::makeAssetId(message.sceneTag));
        const UDA_CinematicScene* scene = path.IsValid() ? Cast<UDA_CinematicScene>(path.TryLoad()) : nullptr;
        if(scene != nullptr){
            musicStateTag = scene->musicStateTag;
        }
    }
    if(musicDirector != nullptr){
        musicDirector->onSceneStarted(musicStateTag);
    }
}

void UAudioSubsystem::onSceneEnded(FGameplayTag channel, const FS_CinematicSceneMessage& message){
    bool isForLocalPlayer = isLocalPlayerState(message.player);
    for(const TObjectPtr<AActor>& actor : message.actors){
        isForLocalPlayer = isForLocalPlayer || isLocalPawn(actor);
    }
    if(!isForLocalPlayer && !sceneMixHandle.isValid()){
        return;   // SceneEnded may carry no actors; a scene we never started is not ours to end
    }
    if(sceneMixHandle.isValid()){
        popMix(sceneMixHandle);
        sceneMixHandle = FS_SoundHandle();
    }
    if(musicDirector != nullptr){
        musicDirector->onSceneEnded();
    }
}

void UAudioSubsystem::onTimeSkipStarted(FGameplayTag channel, const FS_TimeSkipStartedMessage& message){
    if(sleepMixHandle.isValid()){
        popMix(sleepMixHandle);
    }
    // The mix asset's own fade is the default; the message value overrides it for this call.
    const float fade = message.fadeOutSeconds > 0.0f ? message.fadeOutSeconds : -1.0f;
    sleepMixHandle = pushMix(T_Audio_Mix_Sleep, TEXT("TimeSkip"), fade);
}

void UAudioSubsystem::onTimeSkipEnded(FGameplayTag channel, const FS_TimeSkipEndedMessage& message){
    if(sleepMixHandle.isValid()){
        popMix(sleepMixHandle);
        sleepMixHandle = FS_SoundHandle();
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Listener, danger and the pure rules (Steps 9, 11)
// ---------------------------------------------------------------------------------------------------------------

void UAudioSubsystem::attachListener(UAudioListenerComponent* component){
    listener = component;
    syncAmbienceFromWorld();   // a new local player: the beds and parameters start from the live world
}

void UAudioSubsystem::detachListener(UAudioListenerComponent* component){
    if(listener.Get() == component){
        listener.Reset();
    }
}

UAudioListenerComponent* UAudioSubsystem::getListener() const{
    return listener.Get();
}

FVector UAudioSubsystem::getListenerLocation() const{
    const UAudioListenerComponent* component = listener.Get();
    return component != nullptr ? component->getViewLocation() : FVector::ZeroVector;
}

float UAudioSubsystem::getDanger() const{
    const UAudioListenerComponent* component = listener.Get();
    return component != nullptr ? component->getDanger() : 0.0f;
}

int32 UAudioSubsystem::chooseVoiceToDrop(const TArray<FS_VoiceCandidate>& candidates){
    int32 chosen = INDEX_NONE;
    for(int32 index = 0; index < candidates.Num(); index++){
        if(chosen == INDEX_NONE){
            chosen = index;
            continue;
        }
        const FS_VoiceCandidate& current = candidates[chosen];
        const FS_VoiceCandidate& other = candidates[index];
        if(other.priority != current.priority){
            if(other.priority < current.priority){
                chosen = index;   // a lower class loses first
            }
        }else if(!FMath::IsNearlyEqual(other.distance, current.distance)){
            if(other.distance > current.distance){
                chosen = index;   // then the farthest
            }
        }else if(other.startTime < current.startTime){
            chosen = index;       // then the oldest
        }
    }
    return chosen;
}

// ---------------------------------------------------------------------------------------------------------------
// Read-only views for the debug view and the list commands (Step 15)
// ---------------------------------------------------------------------------------------------------------------

void UAudioSubsystem::getMixInfo(TArray<FS_MixInfo>& out) const{
    out.Reset();
    TArray<FS_ActiveMix> ordered = activeMixes;
    ordered.Sort([](const FS_ActiveMix& left, const FS_ActiveMix& right){
        return outranks(left.priority, left.startOrder, right.priority, right.startOrder);   // top first
    });
    const double now = FPlatformTime::Seconds();
    for(int32 index = 0; index < ordered.Num(); index++){
        FS_MixInfo info;
        info.id = ordered[index].id;
        info.mixTag = ordered[index].mixTag;
        info.priority = ordered[index].priority;
        info.secondsSinceStart = now - ordered[index].startTime;
        info.pushedBy = ordered[index].pushedBy;
        info.isWinner = index == 0;
        out.Add(info);
    }
}

int32 UAudioSubsystem::getActiveSoundCount() const{
    return activeSounds.Num();
}

int32 UAudioSubsystem::getPendingThunderCount() const{
    int32 count = 0;
    const UGameInstance* gameInstance = GetGameInstance();
    if(gameInstance == nullptr){
        return 0;
    }
    for(const FTimerHandle& handle : pendingThunder){
        if(gameInstance->GetTimerManager().IsTimerActive(handle)){
            count++;
        }
    }
    return count;
}

#if !UE_BUILD_SHIPPING
void UAudioSubsystem::devSetMappingTable(UDataTable* table){
    mappingTable = table;
    rebuildMappingIndex();
}

FS_SoundHandle UAudioSubsystem::devPushMixObject(USoundMix* mix, int32 priority, FName pushedBy){
    return pushMixInternal(FGameplayTag(), mix, priority, pushedBy, -1.0f);
}

void UAudioSubsystem::devSetUserVolume(USoundMix* mix, USoundClass* soundClass, float volume){
    UWorld* world = getAudioWorld();
    if(world == nullptr || mix == nullptr){
        return;
    }
    UGameplayStatics::PushSoundMixModifier(world, mix);
    setUserVolume(world, mix, soundClass, volume);
}
#endif
