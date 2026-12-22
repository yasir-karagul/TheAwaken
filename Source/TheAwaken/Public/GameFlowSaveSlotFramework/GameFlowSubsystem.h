// Public/GameFlowSaveSlotFramework/GameFlowSubsystem.h
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "Containers/Ticker.h"
#include "GameFlowSaveSlotFramework/00Enums/E_GameFlowSaveSlotFramework.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"
#include "SaveFramework/01Structs/S_SaveFramework.h"   // FS_CharacterRestorePlan
#include "GameFramework/GameplayMessageSubsystem.h"   // FGameplayMessageListenerHandle (the B16 listeners)
#include "GameFlowSubsystem.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenGameFlow, Log, All);   // Doc B22 3.9 names the category LogAwakenGameFlow

/** Blueprint mirror of the state. The loading and menu widgets (Doc B16, B17) bind to it to push and pop their CommonUI layers (decision D5).
 *  Declared here, not in 04Delegates: UHT only reads headers that contain UCLASS, USTRUCT or similar. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FD_GameFlowStateChanged, E_GameFlowState, oldState, E_GameFlowState, newState);

class AAwakenGameMode;
class APlayerController;
class UDifficultySubsystem;
class UGameplayMessageSubsystem;
class USaveSubsystem;

UCLASS()
class THEAWAKEN_API UGameFlowSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    UPROPERTY(BlueprintAssignable, Category = "GameFlow") FD_GameFlowStateChanged onStateChanged;

    // ---- Commands the menus call (Doc B06 4.1). Host or offline only: a client gets NotAuthority. ----
    /** 3.1: stores the name and does nothing else. Selection and commitment are separate steps. */
    UFUNCTION(BlueprintCallable, Category = "GameFlow") void selectSaveSlot(const FString& slotName);
    /** 3.4 with no Load(). Accepted only for a slot with no files (S1-F06); otherwise Save.FailReason.SlotNotEmpty. Decision D3: takes the chosen difficulty. */
    UFUNCTION(BlueprintCallable, Category = "GameFlow") FS_GameFlowResult startNewGame(const FString& slotName, const FS_NewGameSettings& settings);
    /** 3.4 including Load() and the full restore. A never-saved slot starts the opening state, exactly as startNewGame does.
     *  Decision D1: answers Ok at once. If the slot cannot be read, GameFlow.LoadFailed is raised and the state returns to MainMenu. */
    UFUNCTION(BlueprintCallable, Category = "GameFlow") FS_GameFlowResult continueGame(const FString& slotName);
    /** 3.5: the function Doc B02 calls on a single-player death (0.3 reconciliation). Uses the active slot. */
    UFUNCTION(BlueprintCallable, Category = "GameFlow") FS_GameFlowResult requestReloadCurrentSlot();
    /** 3.1: called only after the confirmation of Doc B17 that names the slot. B06 cannot check that the confirmation happened. */
    UFUNCTION(BlueprintCallable, Category = "GameFlow") FS_GameFlowResult deleteSlot(const FString& slotName);
    /** Decision D6, not in 4.1. Quit to the Main Menu from the pause menu. No warning about unsaved progress (3.9, Index A50).
     *  Doc B20 Step 16: with leaveAnyway true the host has confirmed "Leave anyway" while saves are pending: queued requests are dropped, a running write finishes first. */
    UFUNCTION(BlueprintCallable, Category = "GameFlow") FS_GameFlowResult returnToMainMenu(bool leaveAnyway = false);
    /** Doc B20 Step 16. Invalid tag = the host or offline player may leave now. Otherwise the refusal: NotAuthority, Busy, or Save.FailReason.SaveInProgress. Changes nothing. */
    FGameplayTag canReturnToMainMenu(bool leaveAnyway) const;

    // ---- Doc B20 Step 12: the guest's side of a join. A guest never loads a slot, so it has its own three commands. ----
    /** The guest's join is going to travel: MainMenu to Loading. The cover (B16, reason JoinSession) is shown by the session. */
    FS_GameFlowResult beginGuestJoin();
    /** B16's Loading.Finished for the JoinSession cover arrived: Loading to InGame, then GameFlow.ReadyForGameplay on this machine. */
    void completeGuestJoin();
    /** The guest leaves (by choice, kicked, or the host ended the session): Loading, then the Main Menu level. No cover (B16 3.7 hides the switch). */
    FS_GameFlowResult leaveAsGuest();
    /** Decision D6. The Main Menu GameMode calls it from BeginPlay: the menu level is up, the state is MainMenu. */
    UFUNCTION(BlueprintCallable, Category = "GameFlow") void notifyMainMenuReady();
    /** Decision D7. The host's choice for a Character file that failed its check: start this player as a new character. Valid for the next load only.
     *  Doc B17 calls it from the choice dialogue (TODO_B17); until then the dev command Awaken.GameFlow.ContinueAsNewCharacter does. */
    UFUNCTION(BlueprintCallable, Category = "GameFlow") void chooseNewCharacterForRefusedFile();

    // ---- Queries ----
    UFUNCTION(BlueprintPure, Category = "GameFlow")
    E_GameFlowState getState() const{
        return state;
    }
    UFUNCTION(BlueprintPure, Category = "GameFlow")
    FS_ActiveSlotInfo getActiveSlot() const{
        return activeSlot;
    }
    UFUNCTION(BlueprintPure, Category = "GameFlow")
    FString getSelectedSlotName() const{
        return selectedSlotName;
    }
    /** GUIDE CHOICE, PROPOSED (designer, 2026-12-15): the choices made on W_NewGameSetup for a co-op start. The lobby's Start Server hands them to
     *  USessionSubsystem::startServer; the offline path does not use them (it calls startNewGame directly). Not saved, not replicated. */
    UFUNCTION(BlueprintCallable, Category = "GameFlow") void setPendingNewGameSettings(const FS_NewGameSettings& settings){
        pendingNewGameSettings = settings;
    }
    UFUNCTION(BlueprintPure, Category = "GameFlow")
    FS_NewGameSettings getPendingNewGameSettings() const{
        return pendingNewGameSettings;
    }
    bool isLoadAborted() const{
        return loadAborted;
    }
    /** The ordered events of the last load: W2, W3 ..., WorldRestored, P2, P4, P3 ..., LoadCompleted, CoverGone, ReadyForGameplay. Used by the tests and Awaken.GameFlow.Trace. */
    const TArray<FString>& getLoadTrace() const{
        return loadTrace;
    }
    const FS_GameFlowTimings& getLastTimings() const{
        return timings;
    }

    // ---- Called by the GameMode (Doc B19 4). Not Blueprint: only AAwakenGameMode calls them. ----
    /** The game level is up and every GameState component has begun play (AAwakenGameMode::StartPlay). Runs the World restore. */
    void onGameLevelReady(AAwakenGameMode* gameMode);
    /** From inside AAwakenGameMode::onWorldRestoreFinished, before the held players are released (review B06-B21-2). */
    void raiseWorldRestored();
    /** Player restore P1 to P6 for one player (Step 12). */
    FS_GameFlowResult restorePlayer(AAwakenGameMode* gameMode, APlayerController* controller);
    /** A load failed after it began (decision D4). reopenMenu is false only when the level is still the Main Menu. */
    void failLoad(const FGameplayTag& reason, bool reopenMenu);

    // ---- Called by the loading screen (Doc B16 3.2) ----
    /** The cover is fully gone. Doc B16's Loading.Finished message calls this (SIM-LOAD-001). Sets InGame and raises ReadyForGameplay (decision D12). */
    void onCoverGone();

#if !UE_BUILD_SHIPPING
    /** Dev only (Awaken.GameFlow.FailStep): the next restore fails when it reaches the step with this number ("6", "P5c"). Empty = off. */
    void setDevFailStep(const FString& stepNumber);
#endif

private:
    friend class FGameFlowMissingProgressionRecordTest;   // Awaken.GameFlow.MissingProgressionRecord runs the real runWorldRestoreSteps

    // ---- Authority, services, messages ----
    bool isHostOrOffline() const;
    USaveSubsystem* getSave() const;
    UDifficultySubsystem* getDifficulty() const;
    UGameplayMessageSubsystem* getMessages() const;
    void raiseLoadStarted() const;
    void raiseLoadCompleted() const;
    void raiseReadyForGameplay() const;
    void raiseLoadFailed(const FGameplayTag& reason) const;
    void setState(E_GameFlowState newState);
    void addTrace(const FString& entry);

    // ---- The cover of Doc B16 (SIM-LOAD-001/002). One small adapter around ULoadingScreenSubsystem. ----
    void showCover(const TCHAR* reasonTag);
    void openCoverGate(const TCHAR* gateTag);
    void failCover(const FGameplayTag& reason);
    class ULoadingScreenSubsystem* getLoading() const;
    void registerLoadingListeners();
    void unregisterLoadingListeners();
    void onLoadingFinished();
    void onLoadingFailed(const FGameplayTag& reason, const FGameplayTag& failCode);
    void onLoadingRetryRequested(const FGameplayTag& reason);
    void onLoadingReturnToMenuRequested(const FGameplayTag& reason);

    // ---- Transition (Steps 7 and 8) ----
    FS_GameFlowResult checkCanBegin() const;
    void beginLoad(bool isReload);
    void readSlotThenTravel(bool reopenMenuOnFailure);
    FS_GameFlowResult beginLevelTransition();   // Doc B06 4.1, internal: the 3.3 load strategy
    void runAfterCoverLead(TFunction<void()> thenDo);
    void whenSaveIsIdle(TFunction<void()> thenDo);
    void openMainMenuLevel();
    void tryCompleteLoad();

    // ---- Restore (Steps 9, 10 and 12) ----
    void applySaveDataToWorld(AAwakenGameMode* gameMode);   // Doc B06 4.1, internal: the 3.6 restore order
    bool runNewWorldSetup(AAwakenGameMode* gameMode);
    bool runWorldRestoreSteps();
    FS_GameFlowResult runPlayerRestore(AAwakenGameMode* gameMode, APlayerController* controller, const FS_CharacterRestorePlan& plan);

    // ---- State ----
    E_GameFlowState state = E_GameFlowState::MainMenu;
    FS_ActiveSlotInfo activeSlot;
    FString selectedSlotName;
    FS_NewGameSettings newGameSettings;
    FS_NewGameSettings pendingNewGameSettings;   // see setPendingNewGameSettings
    FString newGameSettingsSlot;   // the slot newGameSettings belong to (decision D3)
    bool loadIsReload = false;
    bool worldRestoreDone = false;
    bool localPlayerRestored = false;
    bool loadCompleteRaised = false;   // LoadCompleted went out; only then may onCoverGone set InGame
    bool loadAborted = false;   // failLoad ran: nothing after it may complete the load
    bool usedBackup = false;   // the last read loaded the backup set (decision D11)
    bool refusedFileUsesNewCharacter = false;   // decision D7: valid for the next load only
    float waitedForSaveSeconds = 0.0f;
    FTSTicker::FDelegateHandle saveIdleTicker;
    FTSTicker::FDelegateHandle deferredTicker;
    // ---- Doc B16 wiring ----
    FGameplayTag coverReason;   // the reason of the cover B06 put up (Loading.Reason.MenuToWorld or ReloadSave)
    bool coverShown = false;   // B16 accepted the cover: the load completes on Loading.Finished, not at once
    bool coverFinished = false;   // Loading.Finished arrived for the current cover
    FString retrySlotName;   // the slot of the last failed load, for B16's Try Again
    FGameplayMessageListenerHandle loadingFinishedHandle;
    FGameplayMessageListenerHandle loadingFailedHandle;
    FGameplayMessageListenerHandle loadingRetryHandle;
    FGameplayMessageListenerHandle loadingReturnHandle;

    // ---- Measurement and trace (B22 Index A100) ----
    TArray<FString> loadTrace;
    FS_GameFlowTimings timings;
    double loadStartSeconds = 0.0;
    double levelOpenStartSeconds = 0.0;   // 0 = no level open is being timed (the dev path)

#if !UE_BUILD_SHIPPING
    FString devFailStep;
#endif
};