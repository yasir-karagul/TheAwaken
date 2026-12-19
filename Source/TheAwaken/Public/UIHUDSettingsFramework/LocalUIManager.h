#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "GameplayTagContainer.h"
#include "Containers/Ticker.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "UIHUDSettingsFramework/00Enums/E_UIHUDSettingsFramework.h"
#include "UIHUDSettingsFramework/01Structs/S_UIHUDSettingsFramework.h"
#include "UIHUDSettingsFramework/04Delegates/D_UIHUDSettingsFramework.h"
#include "LoadingScreenFramework/03Interfaces/BPI_LoadingLayerHost.h"
#include "LocalUIManager.generated.h"

class UGameLayoutWidget;
class UHUDRootWidget;
class UCommonActivatableWidget;
class UDA_UIConfig;
class UDA_UIScreenRegistry;
class UEnhancedInputLocalPlayerSubsystem;
class UInputMappingContext;
class APlayerController;
class ACharacter;
class UGameInstance;
class ULocalPlayer;
class APlayerState;
class APawn;
class ULoadingCoverWidget;
class ULoadingFailureWidget;
class UAbilitySystemComponent;
struct FS_CinematicSceneMessage;
struct FS_DialogueNodeReachedMessage;
struct FS_DialogueCompletedMessage;
struct FS_TimeSkipStartedMessage;
struct FS_TimeSkipEndedMessage;
struct FS_ProgressionUnlockMessage;
struct FS_SaveMessage;
struct FS_GrantDroppedMessage;
struct FS_GameFlowLoadStartedMessage;
struct FS_GameFlowEmptyMessage;
struct FS_PeerJoinRejectedMessage;

// One per machine and per local player (B17 section 2). It owns the layers, the input mode, the stack
// rules, the single-player pause and the notice queue. It follows owner states; no gameplay framework
// ever calls into it (Doc00 4.3) except through Gameplay Messages.
UCLASS()
class THEAWAKEN_API ULocalUIManager : public ULocalPlayerSubsystem, public IBPI_LoadingLayerHost{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    // Attach a fresh layout to a local controller (call from BeginPlay of the PlayerController).
    UFUNCTION(BlueprintCallable, Category="UI")
    void attachToController(APlayerController* controller);

    // Called by the PlayerController when it possesses a pawn: reads the life state once and follows
    // Player.State.Incapacitated on the pawn's ability system (Step 9.1, 9.5).
    void onPawnChanged(APawn* pawn);

    // ---- IBPI_LoadingLayerHost (Doc B16 3.2). The cover and the failure dialogue go on the Loading layer. ----
    virtual ULoadingCoverWidget* pushLoadingCover_Implementation(TSubclassOf<ULoadingCoverWidget> coverClass) override;
    virtual void popLoadingCover_Implementation(ULoadingCoverWidget* cover) override;
    virtual ULoadingFailureWidget* pushLoadingFailure_Implementation(TSubclassOf<ULoadingFailureWidget> failureClass) override;
    virtual void popLoadingFailure_Implementation(ULoadingFailureWidget* failure) override;

    // ---- Screens (Step 3.7) ----
    UFUNCTION(BlueprintCallable, Category="UI")
    bool openScreen(FGameplayTag screenTag, FGuid subjectId, FGameplayTag& refusalReason);

    UFUNCTION(BlueprintCallable, Category="UI")
    void closeScreen(FGameplayTag screenTag);

    UFUNCTION(BlueprintCallable, Category="UI")
    void closeTopScreen();

    UFUNCTION(BlueprintPure, Category="UI")
    FGameplayTag getTopScreenTag() const;

    UFUNCTION(BlueprintPure, Category="UI")
    bool isScreenOpen(FGameplayTag screenTag) const;

    UFUNCTION(BlueprintPure, Category="UI")
    E_UIInputMode getInputMode() const;

    UFUNCTION(BlueprintPure, Category="UI")
    int32 getOpenScreenCount() const;

    UCommonActivatableWidget* pushToLayer(E_UILayer layer, TSubclassOf<UCommonActivatableWidget> widgetClass);

    // ---- Keys (Step 5.5) ----
    void pauseKeyPressed();
    void bagKeyPressed();
    void mapKeyPressed();
    void blueprintsKeyPressed();
    void chatKeyPressed();

    // ---- The field tablet (v5, Step 5.5 and 10.10) ----
    // One screen, UI.Screen.Tablet, with a page kept here. Esc opens Settings, M the Map, B the Blueprints.
    // Returns false when the page is refused (Downed, Restrained, Arriving or dead: only Settings) or the screen did not open.
    UFUNCTION(BlueprintCallable, Category="UI")
    bool openTabletPage(E_TabletPage page);

    UFUNCTION(BlueprintPure, Category="UI")
    bool isTabletOpen() const;

    UFUNCTION(BlueprintPure, Category="UI")
    E_TabletPage getTabletPage() const{ return tabletPage; }

    // ---- Owner states. Set only from messages and state reads, never by a framework calling in (Step 5.7) ----
    void setSceneActive(bool active);
    void setLoadingActive(bool active);
    void setDialogueActive(bool active);
    void setBuildToolActive(bool active);
    void setIncapacitated(bool active);
    void setSleepSkipActive(bool active);

    // A scene start or a loading cover closes every Screen, Menu and Confirm entry (B17 3.2).
    // Screens closed by a scene are not reopened afterwards.
    void closeAllScreensForScene();

    // ---- HUD (Step 7.4) ----
    void showHud();
    void removeHud();
    UHUDRootWidget* getHudRoot() const;

    // Reads the local Hide HUD value (Step 13.12).
    bool readHideHudSetting() const;

    // ---- Hand-over from the game flow (Step 12.4). The listener of GameFlow.* calls these ----
    // GameFlow.ReadyForGameplay, after the cover has gone: closes the Menu layer, shows the HUD.
    void onReadyForGameplay();

    // GameFlow.LoadStarted with a reload, or a quit to the menu: removes the HUD root.
    void onLoadStarted();

    // ---- Notices and text (Phase 6) ----
    void queueNotice(const FS_UINoticeRequest& request);

    UFUNCTION(BlueprintCallable, Category="UI")
    void showRefusal(FGameplayTag reasonTag);

    // Text comes only from Doc R10. Until ULocalizationService exists these return a visible marker,
    // so a missing text is never silent. Replace the two bodies when the service exists.
    UFUNCTION(BlueprintPure, Category="UI")
    FText resolveText(FName textKey) const;

    UFUNCTION(BlueprintPure, Category="UI")
    FText resolveReason(FGameplayTag reasonTag) const;

    // ---- The generic confirm overlay (Step 13.7) ----
    // The widget takes its message when it activates.
    bool takeNextConfirm(FS_UIShowConfirmMessage& outMessage);

    // ---- Pure rules, public static so the automation tests can reach them without widgets or a world ----
    static E_UIInputMode pickInputMode(bool loading, bool scene, bool chatOpen, bool dialogue, bool inputOverlay, bool hasTop, E_UIInputMode topMode, bool build);
    static int32 pickNoticeToDrop(const TArray<E_UINoticeKind>& waiting, const TMap<E_UINoticeKind, int32>& orderByKind);

    // The tablet rules (v5): Downed, Restrained, Arriving and dead allow only the Settings page; only the Settings page pauses;
    // a page key lowers, switches, opens or does nothing.
    static bool isTabletPageAllowed(E_TabletPage page, bool incapacitatedNow);
    static bool isPausePage(bool tabletOpen, E_TabletPage page);
    static E_TabletKeyAction pickTabletKeyAction(bool tabletOpen, E_TabletPage shownPage, E_TabletPage pressedPage, bool tabletOnTop, bool chatOpen);

    // Non-shipping debug view (Awaken.Debug.UI, Step 14.3). Empty text in a shipping build.
    FString describeState() const;

    // The kinds of the notices that wait, in the order they will be shown (the one on screen is not in it).
    // Read-only, for the automation tests and the debug view.
    TArray<E_UINoticeKind> getWaitingNoticeKinds() const;

    UPROPERTY(BlueprintAssignable)
    FD_UITopScreenChanged onTopScreenChanged;

    UPROPERTY(BlueprintAssignable)
    FD_UIInputModeChanged onInputModeChanged;

    // v5, PROPOSED: raised when the tablet opens and on every page change, so the tablet widget can switch its page.
    UPROPERTY(BlueprintAssignable)
    FD_UITabletPageChanged onTabletPageChanged;

    UPROPERTY(BlueprintAssignable)
    FD_UINoticeShown onNoticeShown;

    UPROPERTY(BlueprintAssignable)
    FD_UINoticeCleared onNoticeCleared;

    // The refusal reason of the last join that failed on this machine (set before UI.Screen.JoinFailed opens).
    FGameplayTag getLastJoinFailReason() const{ return lastJoinFailReason; }

private:
    void registerMessageListeners();
    void unregisterMessageListeners();
    void handleOpenRequest(FGameplayTag channel, const FS_UIOpenScreenMessage& message);
    void handleCloseRequest(FGameplayTag channel, const FS_UICloseScreenMessage& message);
    void handleRefusalRequest(FGameplayTag channel, const FS_UIShowRefusalMessage& message);
    void handleShowConfirmRequest(FGameplayTag channel, const FS_UIShowConfirmMessage& message);
    void handleSettingsChanged(FGameplayTag channel, const FS_SettingsChangedMessage& message);
    void handleSceneStarted(FGameplayTag channel, const FS_CinematicSceneMessage& message);
    void handleSceneEnded(FGameplayTag channel, const FS_CinematicSceneMessage& message);
    void handleDialogueNodeReached(FGameplayTag channel, const FS_DialogueNodeReachedMessage& message);
    void handleDialogueCompleted(FGameplayTag channel, const FS_DialogueCompletedMessage& message);
    void handleSkipStarted(FGameplayTag channel, const FS_TimeSkipStartedMessage& message);
    void handleSkipEnded(FGameplayTag channel, const FS_TimeSkipEndedMessage& message);
    void handleUnlockGranted(FGameplayTag channel, const FS_ProgressionUnlockMessage& message);
    void handleSaveCompleted(FGameplayTag channel, const FS_SaveMessage& message);
    void handleSaveFailed(FGameplayTag channel, const FS_SaveMessage& message);
    void handleWorldOlderThanCharacter(FGameplayTag channel, const FS_SaveMessage& message);
    void handleGrantDropped(FGameplayTag channel, const FS_GrantDroppedMessage& message);
    void handleGameFlowLoadStarted(FGameplayTag channel, const FS_GameFlowLoadStartedMessage& message);
    void handleGameFlowReady(FGameplayTag channel, const FS_GameFlowEmptyMessage& message);
    void handlePeerJoinRejected(FGameplayTag channel, const FS_PeerJoinRejectedMessage& message);
    void handleIncapacitationTagChanged(const FGameplayTag tag, int32 newCount);
    bool isLocalPlayerState(const APlayerState* playerState) const;
    void noteInputActivity() const;

    void refreshTop();
    E_UIInputMode computeMode() const;
    void applyMode(E_UIInputMode newMode);
    void removeAppliedContexts();
    void closeScreensForIncapacitation();
    void updatePause();
    void toggleByKey(FGameplayTag screenTag);
    void toggleTabletByKey(E_TabletPage page);
    // The one place for a condition on a tablet page (D-107 is open: today none, so it always allows).
    bool canOpenTabletPage(E_TabletPage page, FGameplayTag& reason) const;
    bool isPauseOpen() const;
    bool isLocalHost() const;
    FString getRoleName() const;
    void drawDebug() const;
    ACharacter* getLocalCharacter() const;
    UEnhancedInputLocalPlayerSubsystem* getInputSubsystem() const;
    UGameInstance* getGameInstance() const;
    ULocalPlayer* getOwningLocalPlayer() const;

    void showNextNotice();
    bool onNoticeTick(float deltaTime);
    int32 getNoticeOrder(E_UINoticeKind kind) const;
    FText buildNoticeText(const FS_UINoticeRequest& request) const;

    void broadcastConfirmAnswer(int32 requestId, int32 buttonIndex, bool timedOut) const;
    void answerConfirmsUnopened(const TArray<FS_UIShowConfirmMessage>& messages) const;

    const UDA_UIConfig* getConfig() const;
    const UDA_UIScreenRegistry* getRegistry() const;

    // Weak, no UPROPERTY: Common UI widgets are destroyed when the map changes (B06 3.2), the manager
    // survives and attaches a new layout to the next controller.
    TWeakObjectPtr<UGameLayoutWidget> layout;
    TWeakObjectPtr<UHUDRootWidget> hudRoot;
    TMap<FGameplayTag, TWeakObjectPtr<UCommonActivatableWidget>> openWidgets;

    // The manager's own bookkeeping of what is open and in which order (B17 3.2).
    TArray<FGameplayTag> screenOrder;
    TArray<FGameplayTag> inputOverlayOrder;
    TArray<TWeakObjectPtr<UInputMappingContext>> appliedContexts;
    TArray<FGameplayMessageListenerHandle> listenerHandles;
    FGameplayTag lastJoinFailReason;

    // Incapacitated tag follow (onPawnChanged).
    TWeakObjectPtr<UAbilitySystemComponent> followedAbilitySystem;
    FDelegateHandle incapacitationHandle;
    void stopFollowingAbilitySystem();

    // A cover or failure dialogue built on the viewport because no layout was attached yet.
    TWeakObjectPtr<ULoadingCoverWidget> interimCover;
    TWeakObjectPtr<ULoadingFailureWidget> interimFailure;

    FGameplayTag topScreenTag;
    E_UIInputMode currentMode = E_UIInputMode::Gameplay;

    bool loadingActive = false;
    bool sceneActive = false;
    bool dialogueActive = false;
    bool buildToolActive = false;
    bool incapacitated = false;
    bool sleepSkipActive = false;
    bool singlePlayerPaused = false;
    E_TabletPage tabletPage = E_TabletPage::Settings;

    TArray<FS_UINoticeRequest> noticeQueue;
    FS_UINoticeRequest currentNotice;
    bool noticeShowing = false;
    double currentNoticeShownAt = 0.0;
    // The core ticker, not a world timer: world timers stop while the single-player pause menu has paused
    // the world, and a notice or a confirm countdown must still end then.
    FTSTicker::FDelegateHandle noticeTickerHandle;

    TArray<FS_UIShowConfirmMessage> pendingConfirms;
};