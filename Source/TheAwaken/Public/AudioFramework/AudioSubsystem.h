#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "Engine/StreamableManager.h"
#include "AudioFramework/00Enums/E_AudioFramework.h"
#include "AudioFramework/01Structs/S_AudioFramework.h"
#include "WeatherFramework/00Enums/E_WeatherFramework.h"
#include "GameFlowSaveSlotFramework/00Enums/E_GameFlowSaveSlotFramework.h"
#include "AudioSubsystem.generated.h"

class AAudioZone;
class APawn;
class APlayerState;
class UAudioComponent;
class UAudioListenerComponent;
class UDA_AmbienceBed;
class UDA_AudioMix;
class UDA_AudioTuning;
class UDA_SoundDefinition;
class UDA_SurfaceMap;
class UDA_VoicePool;
class UDataTable;
class UMusicDirector;
class USoundAttenuation;
class USoundBase;
class USoundClass;
class USoundConcurrency;
class USoundMix;

struct FS_CinematicSceneMessage;
struct FS_CosmeticEvent;
struct FS_CraftingItemCraftedMessage;
struct FS_GameFlowEmptyMessage;
struct FS_GameFlowLoadStartedMessage;
struct FS_HotbarChangedMessage;
struct FS_InteractionToggleMessage;
struct FS_LightningFlashMessage;
struct FS_LoadingMessage;
struct FS_ProgressionUnlockMessage;
struct FS_SettingsChangedMessage;
struct FS_TimePhaseChangedMessage;
struct FS_TimeSeasonChangedMessage;
struct FS_TimeSkipEndedMessage;
struct FS_TimeSkipStartedMessage;
struct FS_WeatherChangedMessage;

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenAudio, Log, All);

// The one entry point of Audio (Doc R09 4). A game-instance subsystem: it lives from the main menu to quit,
// so the menu music and the sounds of a world change are not cut by a world change. It creates no sound of its own
// on a dedicated server (ShouldCreateSubsystem).
UCLASS()
class THEAWAKEN_API UAudioSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    // The subsystem of the game instance that owns the world of the context object, or null.
    static UAudioSubsystem* get(const UObject* worldContext);

    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    // ---- The request interface (Doc R09 3.3, Step 6)
    // Every request returns a result. A refused request returns a fail reason. On a machine that has no audio
    // output the handle is invalid and failReason is empty: nothing went wrong.

    // Command. A 3D sound at a point.
    UFUNCTION(BlueprintCallable, Category = "Audio")
    FS_AudioResult playSoundAtLocation(FGameplayTag soundTag, FVector location, FGameplayTag sourceTag, float magnitude = 0.0f);

    // Command. A 3D sound that follows an actor.
    UFUNCTION(BlueprintCallable, Category = "Audio")
    FS_AudioResult playSoundAttached(FGameplayTag soundTag, AActor* actor, FName socket, FGameplayTag sourceTag, float magnitude = 0.0f);

    // Command. A non-spatial sound: UI, a stinger.
    UFUNCTION(BlueprintCallable, Category = "Audio")
    FS_AudioResult play2D(FGameplayTag soundTag, FGameplayTag sourceTag);

    // Command. Step 9.
    UFUNCTION(BlueprintCallable, Category = "Audio")
    FS_AudioResult playVoice(FGameplayTag voiceTag, AActor* speaker, E_VoicePriority priority);

    // Commands.
    UFUNCTION(BlueprintCallable, Category = "Audio")
    void stopSound(const FS_SoundHandle& handle);

    // An empty tag stops everything: sounds, voices, beds and the music.
    UFUNCTION(BlueprintCallable, Category = "Audio")
    void stopForSource(FGameplayTag sourceTag);

    // Commands. Step 7. pushedBy is only for the debug view. fadeInSeconds below 0 uses the fade of the mix asset.
    UFUNCTION(BlueprintCallable, Category = "Audio")
    FS_SoundHandle pushMix(FGameplayTag mixTag, FName pushedBy = NAME_None, float fadeInSeconds = -1.0f);

    UFUNCTION(BlueprintCallable, Category = "Audio")
    void popMix(const FS_SoundHandle& handle);

    // Query.
    UFUNCTION(BlueprintPure, Category = "Audio")
    bool isSoundActive(const FS_SoundHandle& handle) const;

    // Command. Called by the footstep notify, on every machine, for every character it draws (Step 10).
    FS_AudioResult playFootstep(FGameplayTag stateTag, AActor* walker, FVector footLocation);

    // Command. The dialogue speaks to the player: the line is heard in 2D, the speaker only shows the subtitle (Step 9).
    FS_AudioResult playVoiceHeardByTalker(FGameplayTag voiceTag, AActor* speaker, E_VoicePriority priority);

    // Command. Cuts the voice of one speaker. Raises Audio.Voice.Ended with Interrupted.
    void stopVoice(AActor* speaker);
    void stopAllVoices();

    // Command. Writes the player's volume sliders into the user-volume mix (Step 14). Called at start, on Settings.Changed
    // and when a world starts.
    void applyUserVolumes();

    // ---- Listener, zones and ambience (Steps 11, 12)
    void attachListener(UAudioListenerComponent* component);
    void detachListener(UAudioListenerComponent* component);
    UAudioListenerComponent* getListener() const;
    FVector getListenerLocation() const;

    // 0 to 1. The forced value of the dev command wins over the estimate.
    float getDanger() const;

    void registerZone(AAudioZone* zone);
    void unregisterZone(AAudioZone* zone);
    AAudioZone* findZoneAt(const FVector& location) const;
    void setActiveZone(AAudioZone* zone);
    FGameplayTag getActiveLocationTag() const;
    FString getActiveZoneName() const;

    // One call from the listener sample: the zone under the listener, pending beds that have loaded since,
    // the weather strength.
    void sampleAmbience(const FVector& listenerLocation);

    void setAmbienceInput(E_AmbienceInput input, float value);
    float getAmbienceInput(E_AmbienceInput input) const;

    // ---- Music (Step 13)
    UMusicDirector* getMusicDirector() const{
        return musicDirector;
    }

    // ---- Shared small helpers
    UGameplayMessageSubsystem* getMessages() const;
    UWorld* getAudioWorld() const;
    const UDA_AudioTuning* getTuning() const;

    // True while the loading cover blocks sounds of this source (Step 7).
    bool isCoverBlocking(const FGameplayTag& sourceTag) const;

    // ---- Pure rules, public so a test can call them without a world (Steps 7, 9)
    // Doc R09 3.2. The higher priority wins. On equal priority the later start wins (Index A108, S6-F25).
    static bool outranks(int32 priorityA, int64 orderA, int32 priorityB, int64 orderB);

    // Which of the candidates is dropped when the voice limit is reached. The new voice is the last entry.
    // Lowest priority first; among equals the farthest from the listener; among those the oldest.
    // Returns the index into candidates, or INDEX_NONE for an empty list.
    static int32 chooseVoiceToDrop(const TArray<FS_VoiceCandidate>& candidates);

    // ---- Read-only views for the debug view and ListMixes / ListVoices (Step 15)
    void getMixInfo(TArray<FS_MixInfo>& out) const;
    void getVoiceInfo(TArray<FS_VoiceInfo>& out) const;
    int32 getActiveSoundCount() const;
    int32 getPendingThunderCount() const;

#if !UE_BUILD_SHIPPING
    // Test hooks (Step 16). Not part of the game: they let a test run without content assets.
    void devSetMappingTable(UDataTable* table);
    FS_SoundHandle devPushMixObject(USoundMix* mix, int32 priority, FName pushedBy);
    int32 devGetRequestCount() const{
        return devRequestCount;
    }
    void devSetUserVolume(USoundMix* mix, USoundClass* soundClass, float volume);
#endif

private:
    // ---- Types
    struct FS_ActiveSound{
        int32 id = 0;
        FGameplayTag soundTag;
        FGameplayTag sourceTag;
        TWeakObjectPtr<UAudioComponent> component;
    };

    struct FS_ActiveMix{
        int32 id = 0;
        FGameplayTag mixTag;
        int32 priority = 0;
        int64 startOrder = 0;
        TWeakObjectPtr<USoundMix> soundMix;
        FName pushedBy;
        double startTime = 0.0;
        float fadeInOverride = -1.0f;
        float originalFadeIn = 0.0f;
    };

    struct FS_ActiveVoice{
        int32 id = 0;
        TWeakObjectPtr<AActor> speaker;
        FGameplayTag voiceTag;
        E_VoicePriority priority = E_VoicePriority::Ambient;
        double startTime = 0.0;
        float durationSeconds = 0.0f;
        FName textKey;
        TWeakObjectPtr<UAudioComponent> component;
        bool isDucking = false;
        FTimerHandle textOnlyTimer;
    };

    struct FS_PlayingBed{
        TWeakObjectPtr<UAudioComponent> component;
        TWeakObjectPtr<UDA_AmbienceBed> bed;
    };

    // ---- Step 6: request path
    FString roleName() const;   // "Host", "Client" or "Offline" for log lines (Doc B22 3.6)
    const UDA_SoundDefinition* resolveDefinition(const FGameplayTag& soundTag, FGameplayTag& failReason);
    FS_AudioResult startSound(const FGameplayTag& soundTag, const FGameplayTag& sourceTag, float magnitude,
        TFunctionRef<UAudioComponent*(USoundBase*, float, float, USoundAttenuation*, USoundConcurrency*)> spawn);
    bool isOnCooldown(const UDA_SoundDefinition& definition);
    USoundBase* pickSound(const UDA_SoundDefinition& definition);
    void requestAssetLoad(const FSoftObjectPath& path);
    void rememberSound(int32 id, UAudioComponent* component, const FGameplayTag& sourceTag, const FGameplayTag& soundTag);
    void onAudioFinished(UAudioComponent* component);
    void startPreload();
    void onDefinitionsPreloaded();
    void loadTables();
    void rebuildMappingIndex();

    // ---- Step 7: mixes, cover, volumes
    const UDA_AudioMix* resolveMix(const FGameplayTag& mixTag);
    FS_SoundHandle pushMixInternal(const FGameplayTag& mixTag, USoundMix* soundMix, int32 priority, FName pushedBy, float fadeInSeconds);
    void applyMixes();
    void applyMixes(UWorld* world);
    void releaseAllMixes();
    void restoreFadeIn(const TArray<FS_ActiveMix>& removed);
    void applyUserVolumes(UWorld* world);
    void setUserVolume(UWorld* world, USoundMix* mix, USoundClass* soundClass, float volume);
    void openCoverGate();
    void closeCoverGate(const TCHAR* reason);
    void onCoverGateTimeout();
    bool isCoverExempt(const FGameplayTag& sourceTag) const;
    void bindWorldHooks();
    void unbindWorldHooks();

    // ---- Step 8: message adapters
    void registerListeners();
    void unregisterListeners();
    bool isLocalPlayerState(const APlayerState* player) const;
    bool isLocalPawn(const AActor* actor) const;
    void handleContext(const FS_AudioMessageContext& context);
    bool doesRowMatch(const FS_AudioMappingRow& row, const FS_AudioMessageContext& context) const;
    bool isRowLimited(const FS_AudioMappingRow& row);
    void playRow(const FS_AudioMappingRow& row, const FS_AudioMessageContext& context);
    void onCosmeticReceived(FGameplayTag channel, const FS_CosmeticEvent& event);
    void onHotbarChanged(FGameplayTag channel, const FS_HotbarChangedMessage& message);
    void onItemCrafted(FGameplayTag channel, const FS_CraftingItemCraftedMessage& message);
    void onUnlockGranted(FGameplayTag channel, const FS_ProgressionUnlockMessage& message);
    // Interaction.GrabBegun and GrabEnded are server only (S_InteractionFrameworkExtension.h), so only the toggle has an adapter.
    void onToggleStateChanged(FGameplayTag channel, const FS_InteractionToggleMessage& message);
    void onSettingsChanged(FGameplayTag channel, const FS_SettingsChangedMessage& message);
    void onGameFlowLoadStarted(FGameplayTag channel, const FS_GameFlowLoadStartedMessage& message);
    void onGameFlowReady(FGameplayTag channel, const FS_GameFlowEmptyMessage& message);

    // The way back to the main menu (host quit, guest leave, kick) raises no GameFlow.LoadStarted and shows no cover
    // (B16 3.7), so Audio listens to the state change instead (Step 14, item 6).
    UFUNCTION()
    void onGameFlowStateChanged(E_GameFlowState oldState, E_GameFlowState newState);
    void onLoadingFinished(FGameplayTag channel, const FS_LoadingMessage& message);
    void onLoadingFailed(FGameplayTag channel, const FS_LoadingMessage& message);
    void onSceneStarted(FGameplayTag channel, const FS_CinematicSceneMessage& message);
    void onSceneEnded(FGameplayTag channel, const FS_CinematicSceneMessage& message);
    void onTimeSkipStarted(FGameplayTag channel, const FS_TimeSkipStartedMessage& message);
    void onTimeSkipEnded(FGameplayTag channel, const FS_TimeSkipEndedMessage& message);

    // ---- Step 9: voice (AudioSubsystemVoice.cpp)
    FS_AudioResult playVoiceInternal(const FGameplayTag& voiceTag, AActor* speaker, E_VoicePriority priority, bool isHeardByTalker);
    const UDA_VoicePool* resolveVoicePool(const FGameplayTag& voiceTag, FGameplayTag& failReason);
    int32 findVoiceBySpeaker(const AActor* speaker) const;
    void endVoice(int32 index, E_VoiceEndResult result);
    void onVoiceFinished(UAudioComponent* component);
    void onTextOnlyVoiceEnded(int32 voiceId);
    void changeDuckCount(int32 delta);
    void releaseDuck();

    // ---- Step 10: footsteps (AudioSubsystemFootsteps.cpp)
    FGameplayTag resolveSurface(AActor* walker, const FVector& footLocation) const;
    const FS_FootstepRow* findFootstepRow(const FGameplayTag& stateTag, const FGameplayTag& surfaceTag) const;

    // ---- Step 12: ambience (AudioSubsystemAmbience.cpp)
    UDA_AmbienceBed* getReadyBed(const TSoftObjectPtr<UDA_AmbienceBed>& soft);
    UAudioComponent* spawnBed(UDA_AmbienceBed* bed, float blendSeconds);
    void fadeOutBed(UAudioComponent* component, float seconds);
    void applyInputsToBed(const FS_PlayingBed& playing, const E_AmbienceInput* onlyInput) const;
    void startZoneBed();
    void startWeatherBed(E_WeatherType type);
    void stopWeatherBeds();
    void stopAllBeds();
    void syncAmbienceFromWorld();
    void onWeatherChanged(FGameplayTag channel, const FS_WeatherChangedMessage& message);
    void onPhaseChanged(FGameplayTag channel, const FS_TimePhaseChangedMessage& message);
    void onSeasonChanged(FGameplayTag channel, const FS_TimeSeasonChangedMessage& message);
    void onLightningFlash(FGameplayTag channel, const FS_LightningFlashMessage& message);
    void playThunder(FVector place);
    void cancelPendingThunder();   // called by releaseAllMixes() and the GameFlow.LoadStarted handler

    // ---- State
    UPROPERTY(Transient)
    TObjectPtr<UDA_AudioTuning> tuning;

    UPROPERTY(Transient)
    TObjectPtr<UDataTable> mappingTable;

    UPROPERTY(Transient)
    TObjectPtr<UDataTable> footstepTable;

    UPROPERTY(Transient)
    TObjectPtr<UDA_SurfaceMap> surfaceMapAsset;

    UPROPERTY(Transient)
    TObjectPtr<UMusicDirector> musicDirector;

    UPROPERTY(Transient)
    TMap<FGameplayTag, TObjectPtr<UDA_SoundDefinition>> definitionCache;

    UPROPERTY(Transient)
    TMap<FGameplayTag, TObjectPtr<UDA_AudioMix>> mixCache;

    UPROPERTY(Transient)
    TMap<FGameplayTag, TObjectPtr<UDA_VoicePool>> voicePoolCache;

    TMap<int32, FS_ActiveSound> activeSounds;
    TMap<FGameplayTag, double> lastPlayedTime;
    TMap<FGameplayTag, int32> lastPickedIndex;     // so a random pick avoids the last one
    TMap<FGameplayTag, int32> lastPickedVoiceLine;
    TMap<FSoftObjectPath, TSharedPtr<FStreamableHandle>> assetLoadHandles;
    TArray<TSharedPtr<FStreamableHandle>> preloadHandles;

    TMultiMap<FGameplayTag, const FS_AudioMappingRow*> mappingByChannel;
    TMap<const FS_AudioMappingRow*, TArray<double>> rowPlayTimes;   // real time, for maxPerSecond
    TMap<TPair<FGameplayTag, FGameplayTag>, const FS_FootstepRow*> footstepRows;

    TArray<FGameplayMessageListenerHandle> listenerHandles;
    FDelegateHandle worldInitHandle;
    FDelegateHandle worldCleanupHandle;

    TArray<FS_ActiveMix> activeMixes;
    TArray<TWeakObjectPtr<USoundMix>> appliedMixes;   // what the engine has right now
    int64 nextMixOrder = 1;
    int32 nextHandleId = 1;
    TWeakObjectPtr<UWorld> userMixWorld;
    bool isUserVolumesPending = false;

    bool isCoverGateActive = false;
    FTimerHandle coverGateTimer;

    TArray<FS_ActiveVoice> activeVoices;
    int32 duckVoiceCount = 0;
    FS_SoundHandle duckHandle;
    FTimerHandle duckReleaseTimer;

    TWeakObjectPtr<UAudioListenerComponent> listener;
    TArray<TWeakObjectPtr<AAudioZone>> zones;
    TWeakObjectPtr<AAudioZone> activeZone;
    bool isZoneBedPending = false;
    FS_PlayingBed zoneBed;
    FS_PlayingBed zoneBedFading;
    TMap<E_WeatherType, FS_PlayingBed> weatherBeds;
    E_WeatherType pendingWeatherType = E_WeatherType::Clear;
    bool isWeatherBedPending = false;
    TMap<E_AmbienceInput, float> ambienceInputs;
    TArray<FTimerHandle> pendingThunder;

    FS_SoundHandle sceneMixHandle;
    FS_SoundHandle sleepMixHandle;

#if !UE_BUILD_SHIPPING
    int32 devRequestCount = 0;
#endif
};
