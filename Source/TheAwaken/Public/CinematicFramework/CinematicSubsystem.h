#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Engine/StreamableManager.h"
#include "GameplayTagContainer.h"
#include "CinematicFramework/00Enums/E_CinematicFramework.h"
#include "CinematicFramework/01Structs/S_CinematicFramework.h"
#include "CinematicSubsystem.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenCinematic, Log, All);   // Doc B22 3.6

class ALevelSequenceActor;
class APlayerController;
class APlayerState;
class UAbilitySystemComponent;
class UCinematicRelayComponent;
class UDA_CinematicScene;
class UInputMappingContext;
class ULevelSequencePlayer;

// The scene player (Doc R17). A UWorldSubsystem that exists on every machine (Doc B19 3.6).
// Playback is local presentation and is never replicated. The host keeps one unsaved record per player.
UCLASS()
class THEAWAKEN_API UCinematicSubsystem : public UWorldSubsystem{
    GENERATED_BODY()
public:
    static UCinematicSubsystem* get(const UObject* worldContext);
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void Deinitialize() override;

    // ---- Host (Step 7) ----
    // Command. The one entry for Doc B02, B05, B06 and B15. Validates, opens the record, tells the player's machine to play.
    FS_CinematicResult playScene(const FGameplayTag& sceneTag, APlayerState* player, const FGameplayTag& sourceTag);

    // Command. Ends the player's scene early and restores input (Doc R17 4).
    void stopScene(APlayerState* player);

    // Query, host. True while the player has an open record. Sleep, interaction, dialogue and NPC code read this, never the client's lock.
    UFUNCTION(BlueprintPure, Category = "Cinematic")
    bool isPlayerInScene(const APlayerState* player) const;

    // Command, host. Called by the relay when a client confirms it is playing. Starts the safety clock (decision 21).
    void handleClientPlaying(APlayerState* player, const FGameplayTag& sceneTag);

    // Command, host. Called by the relay when a client reports the end of its scene, or that it could not play it (failed, decision 18).
    void handleClientReport(APlayerState* player, const FGameplayTag& sceneTag, bool failed);

    // Command, host. Called by AAwakenGameMode::Logout now, and by the Session.PlayerLeft listener later.
    void handlePlayerLeft(APlayerState* player);

    // Command, host. A host change or a load: closes every record (Doc R17 3.2 c). Also runs in Deinitialize.
    void clearAllRecords();

    // The two end rules that need no world, so the tier 1 tests can call them (Dev Tools and Testing).
    static bool causeSetsOpeningSceneDone(E_CinematicEndCause cause);
    static bool isEndReportTooEarly(bool skippable, double secondsSincePlaying, float lengthSeconds);

    // ---- The player's machine (Step 8) ----
    void playLocalScene(const FGameplayTag& sceneTag, const FGameplayTag& sourceTag, APlayerController* controller);
    void stopLocalScene();

    // Command, local, every machine. A host change, a load, a join or a travel clears the local scene state (Doc R17 3.2, Doc R11 3.6). Reports nothing to the host.
    void clearLocalState();

    // Query, local. True while a scene is loading or playing on this machine (Doc R17 4).
    UFUNCTION(BlueprintPure, Category = "Cinematic")
    bool isScenePlaying() const;

    // Command, local. The Director Blueprint endpoint of a sequence event key calls this (decision 13).
    UFUNCTION(BlueprintCallable, Category = "Cinematic")
    void reportCuePoint(FGameplayTag cueTag);

#if !UE_BUILD_SHIPPING
    // Doc B22: Awaken.Scene.* commands. Dev Tools and Testing.
    FS_CinematicResult devPlayScene(const FGameplayTag& sceneTag, APlayerState* player, const FGameplayTag& sourceTag);
    FString devDescribe(const APlayerState* player) const;
#endif

private:
    // ---- helpers shared by both halves ----
    bool isAuthority() const;
    FString roleName() const;
    bool isLocalPlayer(const APlayerState* player) const;
    UCinematicRelayComponent* getRelay(const APlayerState* player) const;
    UAbilitySystemComponent* getAbilitySystem(const APlayerState* player) const;
    const UDA_CinematicScene* resolveScene(const FGameplayTag& sceneTag, FGameplayTag& failReason);
    void collectSceneActors(const FGameplayTag& sceneTag, TArray<TWeakObjectPtr<AActor>>& actors) const;
    void raiseSceneMessage(const FGameplayTag& channel, const FGameplayTag& sceneTag, const FGameplayTag& sourceTag, const TArray<TWeakObjectPtr<AActor>>& actors, APlayerState* player) const;

    // ---- host ----
    bool isPlayerBusy(const APlayerState* player) const;
    bool isAnyActorInScene(const TArray<TWeakObjectPtr<AActor>>& actors) const;
    bool setProtection(APlayerState* player, bool on);
    void openRecord(APlayerState* player, const UDA_CinematicScene& scene, const FGameplayTag& sceneTag, const FGameplayTag& sourceTag, const TArray<TWeakObjectPtr<AActor>>& actors);
    void closeRecord(APlayerState* player, E_CinematicEndCause cause);
    void onStartTimeout(TWeakObjectPtr<APlayerState> player);
    void onSafetyLimit(TWeakObjectPtr<APlayerState> player);
    void keepPending(APlayerState* player, const FGameplayTag& sceneTag, const FGameplayTag& sourceTag);
    void retryPending(const TWeakObjectPtr<APlayerState>& key);
    void retryAllPending();
    void onPendingTimer();

    TMap<TWeakObjectPtr<APlayerState>, FS_CinematicSceneRecord> records;
    TMap<TWeakObjectPtr<APlayerState>, FS_CinematicPendingRequest> pending;
    FTimerHandle pendingTimer;

    UPROPERTY()
    TMap<FGameplayTag, TObjectPtr<UDA_CinematicScene>> sceneCache;

    // ---- the player's machine (Step 8) ----
    void tryBeginLocalScene();
    void beginLocalScene(const UDA_CinematicScene& scene);
    void startPlayback(const UDA_CinematicScene& scene);
    void finishLocalScene(E_CinematicEndCause cause);
    void lockLocalInput(APlayerController* controller);
    void unlockLocalInput(APlayerController* controller);

    UFUNCTION()
    void onSequenceFinished();

    bool localActive = false;
    // True from the start of Deinitialize. A world being torn down raises no message and sends no call (the router and the controllers may already be gone).
    bool tearingDown = false;
    bool localLocked = false;
    int32 playerStateAttempts = 0;
    FGameplayTag localSceneTag;
    FGameplayTag localSourceTag;
    TWeakObjectPtr<APlayerController> localController;
    TWeakObjectPtr<APlayerState> localPlayerState;
    TArray<TWeakObjectPtr<AActor>> localActors;
    FTimerHandle playerStateTimer;
    TSharedPtr<FStreamableHandle> sequenceLoadHandle;

    // The one blocking context that lockLocalInput added (decision 6).
    UPROPERTY()
    TObjectPtr<UInputMappingContext> localBlockContext;

    UPROPERTY()
    TObjectPtr<ALevelSequenceActor> localSequenceActor;

    UPROPERTY()
    TObjectPtr<ULevelSequencePlayer> localSequencePlayer;
};
