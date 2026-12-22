#include "UIHUDSettingsFramework/LocalUIManager.h"
#include "SessionLobbyFramework/SessionSubsystem.h"
#include "UIHUDSettingsFramework/AwakenUILog.h"
#include "UIHUDSettingsFramework/AwakenUISettings.h"
#include "UIHUDSettingsFramework/DA_UIConfig.h"
#include "UIHUDSettingsFramework/DA_UIScreenRegistry.h"
#include "UIHUDSettingsFramework/GameLayoutWidget.h"
#include "UIHUDSettingsFramework/HUDRootWidget.h"
#include "UIHUDSettingsFramework/BagOpenCheck.h"
#include "UIHUDSettingsFramework/02Tags/T_UIHUDSettingsFramework.h"
#include "UIHUDSettingsFramework/AwakenGameUserSettings.h"
#include "CommonActivatableWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/PlatformTime.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/PlayerState.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystemComponent.h"
#include "Blueprint/UserWidget.h"
#include "LoadingScreenFramework/LoadingCoverWidget.h"
#include "LoadingScreenFramework/LoadingFailureWidget.h"
#include "LoadingScreenFramework/AwakenLoadingSettings.h"
#include "GameFlowSaveSlotFramework/01Structs/S_GameFlowSaveSlotFramework.h"
#include "GameFlowSaveSlotFramework/02Tags/T_GameFlowSaveSlotFramework.h"
#include "LocalizationFramework/LocalizationService.h"
#include "CinematicFramework/01Structs/S_CinematicFramework.h"
#include "CinematicFramework/02Tags/T_CinematicFramework.h"
#include "DialogueFramework/DialogueComponent.h"
#include "DialogueFramework/01Structs/S_DialogueFramework.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"
#include "TimeFramework/TimeSubsystem.h"
#include "TimeFramework/01Structs/S_TimeFramework.h"
#include "TimeFramework/02Tags/T_TimeFramework.h"
#include "ProgressionFramework/01Structs/S_ProgressionFramework.h"
#include "ProgressionFramework/02Tags/T_ProgressionFramework.h"
#include "SaveFramework/01Structs/S_SaveFramework.h"
#include "SaveFramework/02Tags/T_SaveFramework.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "SessionHandshakeFramework/01Structs/S_SessionHandshakeFramework.h"
#include "SessionHandshakeFramework/02Tags/T_SessionHandshakeFramework.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/EnvironmentManager.h"
#include "GameFrameworkClassTable/AwakenPlayerController.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "DifficultyFramework/01Structs/S_DifficultyFramework.h"

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> debugUiVariable(
    TEXT("Awaken.Debug.UI"),
    0,
    TEXT("Draws the UI manager state on screen (non-shipping). Local, never replicated."));

static constexpr uint64 debugUiMessageKey = 0x41574B55;
#endif

// ---------------------------------------------------------------------------
// Lifetime
// ---------------------------------------------------------------------------

void ULocalUIManager::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    registerMessageListeners();
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] ULocalUIManager initialized"), *getRoleName());
}

void ULocalUIManager::Deinitialize(){
    stopFollowingAbilitySystem();
    unregisterMessageListeners();
    if(noticeTickerHandle.IsValid()){
        FTSTicker::GetCoreTicker().RemoveTicker(noticeTickerHandle);
        noticeTickerHandle.Reset();
    }
    Super::Deinitialize();
}

// A plain Cast on the outer, so this class does not depend on how the engine's GetLocalPlayer() treats an
// outer that is not a local player. The automation tests build a manager without a local player; every
// helper below accepts null.
ULocalPlayer* ULocalUIManager::getOwningLocalPlayer() const{
    return Cast<ULocalPlayer>(GetOuter());
}

const UDA_UIConfig* ULocalUIManager::getConfig() const{
    const UAwakenUISettings* settings = GetDefault<UAwakenUISettings>();
    if(settings == nullptr){
        return nullptr;
    }
    return settings->config.LoadSynchronous();
}

const UDA_UIScreenRegistry* ULocalUIManager::getRegistry() const{
    const UAwakenUISettings* settings = GetDefault<UAwakenUISettings>();
    if(settings == nullptr){
        return nullptr;
    }
    return settings->screenRegistry.LoadSynchronous();
}

UGameInstance* ULocalUIManager::getGameInstance() const{
    ULocalPlayer* localPlayer = getOwningLocalPlayer();
    return (localPlayer != nullptr) ? localPlayer->GetGameInstance() : nullptr;
}

UEnhancedInputLocalPlayerSubsystem* ULocalUIManager::getInputSubsystem() const{
    ULocalPlayer* localPlayer = getOwningLocalPlayer();
    return (localPlayer != nullptr) ? localPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
}

ACharacter* ULocalUIManager::getLocalCharacter() const{
    ULocalPlayer* localPlayer = getOwningLocalPlayer();
    if(localPlayer == nullptr){
        return nullptr;
    }
    APlayerController* controller = localPlayer->GetPlayerController(localPlayer->GetWorld());
    return (controller != nullptr) ? controller->GetCharacter() : nullptr;
}

bool ULocalUIManager::isLocalHost() const{
    ULocalPlayer* localPlayer = getOwningLocalPlayer();
    if(localPlayer == nullptr || localPlayer->GetWorld() == nullptr){
        return true;
    }
    return localPlayer->GetWorld()->GetNetMode() != NM_Client;
}

FString ULocalUIManager::getRoleName() const{
    ULocalPlayer* localPlayer = getOwningLocalPlayer();
    return getUIRoleName((localPlayer != nullptr) ? localPlayer->GetWorld() : nullptr);
}

// v5: the pause menu is the Settings page of the tablet. Blueprints and Map never pause.
bool ULocalUIManager::isPauseOpen() const{
    return isPausePage(isTabletOpen(), tabletPage);
}

// ---------------------------------------------------------------------------
// IBPI_LoadingLayerHost (Doc B16 3.2, B17 3.15)
// ---------------------------------------------------------------------------

ULoadingCoverWidget* ULocalUIManager::pushLoadingCover_Implementation(TSubclassOf<ULoadingCoverWidget> coverClass){
    if(coverClass == nullptr){
        return nullptr;
    }
    // The HUD of a reload is taken down by GameFlow.LoadStarted (handleGameFlowLoadStarted), not here.
    UGameInstance* gameInstance = getGameInstance();
    setLoadingActive(true);

    ULoadingCoverWidget* cover = nullptr;
    if(layout.IsValid()){
        cover = Cast<ULoadingCoverWidget>(layout->pushToLayer(E_UILayer::Loading, coverClass));
    }
    if(cover == nullptr && gameInstance != nullptr){
        // No layout yet (boot, or a map change before the controller's BeginPlay): the same viewport
        // path B16 uses without a host, so the cover is never missing.
        cover = CreateWidget<ULoadingCoverWidget>(gameInstance, coverClass);
        if(cover != nullptr){
            cover->AddToViewport(GetDefault<UAwakenLoadingSettings>()->interimViewportZOrder);
            cover->ActivateWidget();
            interimCover = cover;
        }
    }
    return cover;
}

void ULocalUIManager::popLoadingCover_Implementation(ULoadingCoverWidget* cover){
    if(cover != nullptr){
        if(interimCover.Get() == cover){
            cover->DeactivateWidget();
            cover->RemoveFromParent();
            interimCover.Reset();
        }
        else if(layout.IsValid()){
            layout->removeFromLayer(E_UILayer::Loading, cover);
        }
    }
    setLoadingActive(false);
}

ULoadingFailureWidget* ULocalUIManager::pushLoadingFailure_Implementation(TSubclassOf<ULoadingFailureWidget> failureClass){
    if(failureClass == nullptr){
        return nullptr;
    }
    ULoadingFailureWidget* failure = nullptr;
    if(layout.IsValid()){
        failure = Cast<ULoadingFailureWidget>(layout->pushToLayer(E_UILayer::Loading, failureClass));
    }
    UGameInstance* gameInstance = getGameInstance();
    if(failure == nullptr && gameInstance != nullptr){
        failure = CreateWidget<ULoadingFailureWidget>(gameInstance, failureClass);
        if(failure != nullptr){
            failure->AddToViewport(GetDefault<UAwakenLoadingSettings>()->interimViewportZOrder + 1);
            failure->ActivateWidget();
            interimFailure = failure;
        }
    }
    return failure;
}

void ULocalUIManager::popLoadingFailure_Implementation(ULoadingFailureWidget* failure){
    if(failure == nullptr){
        return;
    }
    if(interimFailure.Get() == failure){
        failure->DeactivateWidget();
        failure->RemoveFromParent();
        interimFailure.Reset();
    }
    else if(layout.IsValid()){
        layout->removeFromLayer(E_UILayer::Loading, failure);
    }
}

// ---------------------------------------------------------------------------
// Messages this framework owns
// ---------------------------------------------------------------------------

void ULocalUIManager::registerMessageListeners(){
    UGameInstance* gameInstance = getGameInstance();
    if(gameInstance == nullptr){
        return;
    }
    UGameplayMessageSubsystem* router = gameInstance->GetSubsystem<UGameplayMessageSubsystem>();
    if(router == nullptr){
        UE_LOG(LogAwakenUI, Error, TEXT("[%s] Gameplay Message Subsystem not found: the UI cannot listen"), *getRoleName());
        return;
    }

    listenerHandles.Add(router->RegisterListener(T_UI_Request_OpenScreen, this, &ULocalUIManager::handleOpenRequest));
    listenerHandles.Add(router->RegisterListener(T_UI_Request_CloseScreen, this, &ULocalUIManager::handleCloseRequest));
    listenerHandles.Add(router->RegisterListener(T_UI_Request_ShowRefusal, this, &ULocalUIManager::handleRefusalRequest));
    listenerHandles.Add(router->RegisterListener(T_UI_Request_ShowConfirm, this, &ULocalUIManager::handleShowConfirmRequest));
    listenerHandles.Add(router->RegisterListener(T_Settings_Changed, this, &ULocalUIManager::handleSettingsChanged));

    // The owner frameworks' messages that exist in this project. Each handler only calls the public
    // functions of this class (setSceneActive, setSleepSkipActive, queueNotice, onReadyForGameplay, ...).
    listenerHandles.Add(router->RegisterListener(T_Cinematic_SceneStarted, this, &ULocalUIManager::handleSceneStarted));
    listenerHandles.Add(router->RegisterListener(T_Cinematic_SceneEnded, this, &ULocalUIManager::handleSceneEnded));
    listenerHandles.Add(router->RegisterListener(T_Time_SkipStarted, this, &ULocalUIManager::handleSkipStarted));
    listenerHandles.Add(router->RegisterListener(T_Time_SkipEnded, this, &ULocalUIManager::handleSkipEnded));
    listenerHandles.Add(router->RegisterListener(T_Progression_UnlockGranted, this, &ULocalUIManager::handleUnlockGranted));
    listenerHandles.Add(router->RegisterListener(T_Save_Completed, this, &ULocalUIManager::handleSaveCompleted));
    listenerHandles.Add(router->RegisterListener(T_Save_Failed, this, &ULocalUIManager::handleSaveFailed));
    listenerHandles.Add(router->RegisterListener(T_Save_WorldOlderThanCharacter, this, &ULocalUIManager::handleWorldOlderThanCharacter));
    listenerHandles.Add(router->RegisterListener(T_Inventory_GrantDropped, this, &ULocalUIManager::handleGrantDropped));
    listenerHandles.Add(router->RegisterListener(T_GameFlow_LoadStarted, this, &ULocalUIManager::handleGameFlowLoadStarted));
    listenerHandles.Add(router->RegisterListener(T_GameFlow_ReadyForGameplay, this, &ULocalUIManager::handleGameFlowReady));
    listenerHandles.Add(router->RegisterListener(T_Session_PeerJoinRejected, this, &ULocalUIManager::handlePeerJoinRejected));
    listenerHandles.Add(router->RegisterListener(T_Dialogue_NodeReached, this, &ULocalUIManager::handleDialogueNodeReached));
    listenerHandles.Add(router->RegisterListener(T_Dialogue_Completed, this, &ULocalUIManager::handleDialogueCompleted));

    // STILL OWNER WIRING: these owners have no tags or message structs in the project yet, so there is
    // nothing to listen to: Checkpoint.* (Doc R12
    // Downed/Dead/Respawned), Survival.Meter.TierChanged (Doc B09). When one exists, add one RegisterListener
    // line here and a handler that calls setDialogueActive, setIncapacitated, ... on this class.
}

void ULocalUIManager::unregisterMessageListeners(){
    for(int32 index = 0; index < listenerHandles.Num(); index++){
        listenerHandles[index].Unregister();
    }
    listenerHandles.Reset();
}

void ULocalUIManager::handleOpenRequest(FGameplayTag channel, const FS_UIOpenScreenMessage& message){
    // A crafting station opens the bag through this request: only the place checks are skipped.
    if(message.screenTag == T_UI_Screen_Bag){
        FGameplayTag reason;
        if(!UBagOpenCheck::canOpenBag(getLocalCharacter(), true, reason)){
            if(reason.IsValid()){
                showRefusal(reason);
            }
            return;
        }
    }

    FGameplayTag refusal;
    openScreen(message.screenTag, message.subjectId, refusal);
    if(refusal.IsValid()){
        showRefusal(refusal);
    }
}

void ULocalUIManager::handleCloseRequest(FGameplayTag channel, const FS_UICloseScreenMessage& message){
    closeScreen(message.screenTag);
}

void ULocalUIManager::handleRefusalRequest(FGameplayTag channel, const FS_UIShowRefusalMessage& message){
    showRefusal(message.reasonTag);
}

void ULocalUIManager::handleSceneStarted(FGameplayTag channel, const FS_CinematicSceneMessage& message){
    if(isLocalPlayerState(message.player)){
        setSceneActive(true);
    }
}

void ULocalUIManager::handleSceneEnded(FGameplayTag channel, const FS_CinematicSceneMessage& message){
    if(isLocalPlayerState(message.player)){
        setSceneActive(false);
    }
}

// Doc R11 5 / B17 3.3. The screen opens on the first node and closes on Completed. The input mode follows setDialogueActive.
void ULocalUIManager::handleDialogueNodeReached(FGameplayTag channel, const FS_DialogueNodeReachedMessage& message){
    if(!isLocalPlayerState(message.player)){
        return;   // the host also hears a guest's messages; only the talking player's own machine draws
    }
    if(dialogueActive){
        return;   // the screen is open and reads the later nodes itself
    }

    // F1. Open the screen FIRST. dialogueActive switches the input mode to Dialogue whatever is on screen (pickInputMode), so it is
    // set only once there is a screen to answer that input mode.
    FGameplayTag refusal;
    if(openScreen(T_UI_Screen_Dialogue, message.npcId, refusal)){
        setDialogueActive(true);
        return;
    }

    // openScreen sets a refusal tag only for HostOnly and Incapacitated. A screen missing from DA_UIScreenRegistry, a missing widget
    // class or a failed push returns false with NO tag, so this log line is the only sign of those.
    UE_LOG(LogAwakenUI, Error, TEXT("[%s] The dialogue screen did not open for NPC %s (refusal '%s'). Check DA_UIScreenRegistry and the widget class (guide Step 14.4)."),
        *getRoleName(), *message.npcId.ToString(), *refusal.ToString());
    if(refusal.IsValid()){
        showRefusal(refusal);
    }

    // The host still holds this player. Ask it to end the conversation now instead of at the idle time.
    ULocalPlayer* localPlayer = getOwningLocalPlayer();
    APlayerController* controller = localPlayer != nullptr ? localPlayer->GetPlayerController(localPlayer->GetWorld()) : nullptr;
    UDialogueComponent* dialogue = UDialogueComponent::findForPlayer(controller);
    if(dialogue != nullptr){
        dialogue->requestClose();
    }
}

void ULocalUIManager::handleDialogueCompleted(FGameplayTag channel, const FS_DialogueCompletedMessage& message){
    if(!isLocalPlayerState(message.player)){
        return;
    }
    setDialogueActive(false);
    closeScreen(T_UI_Screen_Dialogue);
}

void ULocalUIManager::handleSkipStarted(FGameplayTag channel, const FS_TimeSkipStartedMessage& message){
    setSleepSkipActive(true);
}

void ULocalUIManager::handleSkipEnded(FGameplayTag channel, const FS_TimeSkipEndedMessage& message){
    setSleepSkipActive(false);
}

void ULocalUIManager::handleUnlockGranted(FGameplayTag channel, const FS_ProgressionUnlockMessage& message){
    // Story unlocks are announced by the story, not by a notice line (B17 3.8). A discovery shows no notice (R06 open item 16).
    if(message.unlockedTag.MatchesTag(T_Progression_Story.GetTag()) || message.unlockedTag.MatchesTag(T_Progression_Discovery.GetTag())){
        return;
    }
    FS_UINoticeRequest request;
    request.kind = E_UINoticeKind::Unlocked;
    request.textKey = FName(TEXT("UI.Notice.Unlocked"));
    queueNotice(request);
}

void ULocalUIManager::handleSaveCompleted(FGameplayTag channel, const FS_SaveMessage& message){
    if(!isLocalPlayerState(message.player)){
        return;
    }
    FS_UINoticeRequest request;
    request.kind = E_UINoticeKind::SaveSucceeded;
    request.textKey = FName(TEXT("UI.Notice.SaveSucceeded"));
    queueNotice(request);
}

void ULocalUIManager::handleSaveFailed(FGameplayTag channel, const FS_SaveMessage& message){
    if(!isLocalPlayerState(message.player)){
        return;
    }
    FS_UINoticeRequest request;
    request.kind = E_UINoticeKind::SaveFailed;
    request.textKey = FName(TEXT("UI.Notice.SaveFailed"));
    request.reasonTag = message.failReasonTag;
    queueNotice(request);
}

void ULocalUIManager::handleWorldOlderThanCharacter(FGameplayTag channel, const FS_SaveMessage& message){
    if(!isLocalPlayerState(message.player)){
        return;
    }
    FS_UINoticeRequest request;
    request.kind = E_UINoticeKind::WorldOlderThanCharacter;
    request.textKey = FName(TEXT("UI.Notice.WorldOlderThanCharacter"));
    queueNotice(request);
}

void ULocalUIManager::handleGrantDropped(FGameplayTag channel, const FS_GrantDroppedMessage& message){
    if(!isLocalPlayerState(message.player)){
        return;
    }
    FS_UINoticeRequest request;
    request.kind = E_UINoticeKind::ItemDidNotFit;
    request.textKey = FName(TEXT("UI.Notice.ItemDidNotFit"));
    request.count = FMath::Max(1, message.quantity);
    queueNotice(request);
}

// Step 12.4: the hand-over is Doc B06's GameFlow.ReadyForGameplay (local on every machine). The Menu layer goes away
// and the HUD appears. A reload takes the HUD down first (GameFlow.LoadStarted with isReload). A quit to the menu
// changes the map, which destroys the widgets (B06 3.2); attachToController builds a fresh layout for the menu map.
void ULocalUIManager::handleGameFlowLoadStarted(FGameplayTag channel, const FS_GameFlowLoadStartedMessage& message){
    if(message.isReload){
        onLoadStarted();
    }
}

void ULocalUIManager::handleGameFlowReady(FGameplayTag channel, const FS_GameFlowEmptyMessage& message){
    onReadyForGameplay();
}

void ULocalUIManager::handlePeerJoinRejected(FGameplayTag channel, const FS_PeerJoinRejectedMessage& message){
    // Only the machine that was refused shows the join-failed screen; the host raises the message too.
    if(!message.localToRejectedPeer){
        return;
    }
    lastJoinFailReason = message.failReasonTag;   // read by the join-failed screen when it opens
    FGameplayTag refusal;
    openScreen(T_UI_Screen_JoinFailed, FGuid(), refusal);
}

void ULocalUIManager::noteInputActivity() const{
    ULocalPlayer* localPlayer = getOwningLocalPlayer();
    AAwakenPlayerController* controller = localPlayer != nullptr ? Cast<AAwakenPlayerController>(localPlayer->GetPlayerController(localPlayer->GetWorld())) : nullptr;
    if(controller != nullptr){
        controller->noteInputActivity();
    }
}

bool ULocalUIManager::isLocalPlayerState(const APlayerState* playerState) const{
    ULocalPlayer* localPlayer = getOwningLocalPlayer();
    if(localPlayer == nullptr || playerState == nullptr){
        return false;
    }
    const APlayerController* controller = localPlayer->GetPlayerController(localPlayer->GetWorld());
    return controller != nullptr && controller->PlayerState == playerState;
}

void ULocalUIManager::handleIncapacitationTagChanged(const FGameplayTag tag, int32 newCount){
    setIncapacitated(newCount > 0);
}

void ULocalUIManager::stopFollowingAbilitySystem(){
    if(followedAbilitySystem.IsValid() && incapacitationHandle.IsValid()){
        followedAbilitySystem->RegisterGameplayTagEvent(T_Player_State_Incapacitated, EGameplayTagEventType::NewOrRemoved).Remove(incapacitationHandle);
    }
    incapacitationHandle.Reset();
    followedAbilitySystem.Reset();
}

void ULocalUIManager::onPawnChanged(APawn* pawn){
    stopFollowingAbilitySystem();
    const IAbilitySystemInterface* abilityOwner = Cast<IAbilitySystemInterface>(pawn);
    UAbilitySystemComponent* abilitySystem = abilityOwner != nullptr ? abilityOwner->GetAbilitySystemComponent() : nullptr;
    if(abilitySystem == nullptr){
        return;
    }
    followedAbilitySystem = abilitySystem;
    incapacitationHandle = abilitySystem->RegisterGameplayTagEvent(T_Player_State_Incapacitated, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ULocalUIManager::handleIncapacitationTagChanged);
    // A machine that reconnects while Dead or Downed missed the message: read the state once.
    setIncapacitated(abilitySystem->HasMatchingGameplayTag(T_Player_State_Incapacitated));
}

void ULocalUIManager::handleSettingsChanged(FGameplayTag channel, const FS_SettingsChangedMessage& message){
    // The UI re-reads exactly one value (Step 13.12). Screens that cached a setting rebuild themselves.
    if(hudRoot.IsValid()){
        hudRoot->setHiddenBySetting(readHideHudSetting());
    }

    // The values other frameworks read from the settings store (Step 13.12): the camera comfort values and
    // the press-once switch on the controller, and the environment presentation, which re-reads the
    // engine quality levels (Doc B21 AEnvironmentManager::notifySettingsChanged, called by B17 after this message).
    ULocalPlayer* localPlayer = getOwningLocalPlayer();
    if(localPlayer != nullptr){
        UWorld* world = localPlayer->GetWorld();
        AAwakenPlayerController* controller = Cast<AAwakenPlayerController>(localPlayer->GetPlayerController(world));
        if(controller != nullptr){
            controller->refreshSettings();
        }
        AEnvironmentManager* environment = AEnvironmentManager::find(world);
        if(environment != nullptr){
            environment->notifySettingsChanged();
        }
    }
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

void ULocalUIManager::attachToController(APlayerController* controller){
    if(controller == nullptr || !controller->IsLocalController()){
        return;
    }

    const UDA_UIConfig* config = getConfig();
    if(config == nullptr){
        UE_LOG(LogAwakenUI, Error, TEXT("[%s] No DA_UIConfig set in Project Settings > Awaken > UI"), *getRoleName());
        return;
    }

    TSubclassOf<UGameLayoutWidget> layoutClass = config->layoutClass.LoadSynchronous();
    if(layoutClass == nullptr){
        UE_LOG(LogAwakenUI, Error, TEXT("[%s] DA_UIConfig has no layout class"), *getRoleName());
        return;
    }

    // A previous layout of the same world (a re-attach) must not stay on screen.
    if(layout.IsValid()){
        layout->RemoveFromParent();
    }
    layout.Reset();
    hudRoot.Reset();
    removeAppliedContexts();

    openWidgets.Reset();
    screenOrder.Reset();
    inputOverlayOrder.Reset();
    pendingConfirms.Reset();
    topScreenTag = FGameplayTag();
    singlePlayerPaused = false;
    tabletPage = E_TabletPage::Settings;

    UGameLayoutWidget* newLayout = CreateWidget<UGameLayoutWidget>(controller, layoutClass);
    if(newLayout == nullptr){
        UE_LOG(LogAwakenUI, Error, TEXT("[%s] Could not create the game layout widget"), *getRoleName());
        return;
    }
    newLayout->AddToPlayerScreen(0);
    layout = newLayout;

    applyMode(computeMode());
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Layout attached to controller %s"), *getRoleName(), *controller->GetName());

    // A machine that reconnects during a group sleep skip missed the SkipStarted message: read it once.
    // (The life state is read once in onPawnChanged, when the controller possesses its pawn.)
    const UTimeSubsystem* timeSubsystem = UTimeSubsystem::get(controller);
    if(timeSubsystem != nullptr){
        setSleepSkipActive(timeSubsystem->isGroupSleepSkipRunning());
    }
}

UCommonActivatableWidget* ULocalUIManager::pushToLayer(E_UILayer layerToUse, TSubclassOf<UCommonActivatableWidget> widgetClass){
    if(!layout.IsValid()){
        return nullptr;
    }
    return layout->pushToLayer(layerToUse, widgetClass);
}

// ---------------------------------------------------------------------------
// Open and close (Step 3.7): the stack rules of B17 3.2 and 3.5
// ---------------------------------------------------------------------------

bool ULocalUIManager::openScreen(FGameplayTag screenTag, FGuid subjectId, FGameplayTag& refusalReason){
    refusalReason = FGameplayTag();

    const UDA_UIScreenRegistry* registry = getRegistry();
    if(registry == nullptr){
        return false;
    }

    const FS_UIScreenEntry* entry = registry->findScreen(screenTag);
    if(entry == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] openScreen: %s is not in DA_UIScreenRegistry"), *getRoleName(), *screenTag.ToString());
        return false;
    }

    // The host check here is a local convenience. The real host check is the owning framework's (Doc02 19.6).
    if(entry->hostOnly && !isLocalHost()){
        refusalReason = FGameplayTag::RequestGameplayTag(FName("Interaction.FailReason.HostOnly"), false);
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] openScreen: %s refused, reason %s"), *getRoleName(), *screenTag.ToString(), *refusalReason.ToString());
        return false;
    }

    // The "allowed while incapacitated" flag is read only for Screen-layer rows (B17 3.14).
    if(entry->layer == E_UILayer::Screen && incapacitated && !entry->allowedWhileIncapacitated){
        refusalReason = FGameplayTag::RequestGameplayTag(FName("Interaction.FailReason.NotAllowedInState"), false);
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] openScreen: %s refused, reason %s"), *getRoleName(), *screenTag.ToString(), *refusalReason.ToString());
        return false;
    }

    if(openWidgets.Contains(screenTag)){
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] openScreen: %s already open, nothing to do"), *getRoleName(), *screenTag.ToString());
        return false;
    }

    // Loaded when first opened. If the bag opens with a visible hitch, switch to an async load (Step 11.7).
    TSubclassOf<UCommonActivatableWidget> widgetClass = entry->widgetClass.LoadSynchronous();
    if(widgetClass == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] openScreen: %s has no widget class in the registry"), *getRoleName(), *screenTag.ToString());
        return false;
    }

    UCommonActivatableWidget* widget = pushToLayer(entry->layer, widgetClass);
    if(widget == nullptr){
        return false;
    }

    openWidgets.Add(screenTag, widget);
    if(entry->layer == E_UILayer::Screen || entry->layer == E_UILayer::Menu){
        screenOrder.Add(screenTag);
    }
    if(entry->layer == E_UILayer::Overlay && entry->takesInput){
        inputOverlayOrder.Add(screenTag);
    }
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Screen opened: %s"), *getRoleName(), *screenTag.ToString());
    refreshTop();
    return true;
}

void ULocalUIManager::closeScreen(FGameplayTag screenTag){
    TWeakObjectPtr<UCommonActivatableWidget>* found = openWidgets.Find(screenTag);
    if(found == nullptr){
        return;
    }
    UCommonActivatableWidget* widget = found->Get();
    openWidgets.Remove(screenTag);

    const UDA_UIScreenRegistry* registry = getRegistry();
    const FS_UIScreenEntry* entry = (registry != nullptr) ? registry->findScreen(screenTag) : nullptr;
    if(entry != nullptr && layout.IsValid() && widget != nullptr){
        layout->removeFromLayer(entry->layer, widget);
    }

    screenOrder.Remove(screenTag);
    inputOverlayOrder.Remove(screenTag);
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Screen closed: %s"), *getRoleName(), *screenTag.ToString());
    refreshTop();

    // A waiting confirm request opens as soon as the shown one has closed (Step 13.7).
    if(screenTag == T_UI_Screen_Confirm && pendingConfirms.Num() > 0){
        FGameplayTag refusal;
        if(!openScreen(T_UI_Screen_Confirm, FGuid(), refusal)){
            TArray<FS_UIShowConfirmMessage> stuck = pendingConfirms;
            pendingConfirms.Reset();
            answerConfirmsUnopened(stuck);
        }
    }
}

void ULocalUIManager::closeTopScreen(){
    if(screenOrder.Num() > 0){
        closeScreen(screenOrder.Last());
    }
}

FGameplayTag ULocalUIManager::getTopScreenTag() const{
    return topScreenTag;
}

bool ULocalUIManager::isScreenOpen(FGameplayTag screenTag) const{
    return openWidgets.Contains(screenTag);
}

E_UIInputMode ULocalUIManager::getInputMode() const{
    return currentMode;
}

int32 ULocalUIManager::getOpenScreenCount() const{
    return screenOrder.Num();
}

void ULocalUIManager::closeAllScreensForScene(){
    // Confirm requests that are waiting get their default answer, so no caller waits for ever.
    TArray<FS_UIShowConfirmMessage> queued = pendingConfirms;
    pendingConfirms.Reset();

    TArray<FGameplayTag> toClose = screenOrder;
    for(int32 index = toClose.Num() - 1; index >= 0; index--){
        closeScreen(toClose[index]);
    }
    closeScreen(T_UI_Screen_Confirm);

    answerConfirmsUnopened(queued);
}

void ULocalUIManager::closeScreensForIncapacitation(){
    const UDA_UIScreenRegistry* registry = getRegistry();
    if(registry == nullptr){
        return;
    }

    // B17 3.2: every Screen-stack entry closes except the tablet's Settings page and what was opened from it.
    // v5: the tablet stays only on its Settings page; Blueprints and Map close with it. A screen stays if the
    // registry allows it while incapacitated AND (the tablet is below it, or it is not a pause-family screen,
    // such as the chat entry). A screen opened from the bag has no tablet below it, so it closes with the bag.
    bool pauseBelow = false;
    TArray<FGameplayTag> toClose;
    for(int32 index = 0; index < screenOrder.Num(); index++){
        const FGameplayTag tag = screenOrder[index];
        if(tag == T_UI_Screen_Tablet.GetTag()){
            if(tabletPage != E_TabletPage::Settings){
                toClose.Add(tag);
            }
            pauseBelow = true;
            continue;
        }
        const FS_UIScreenEntry* entry = registry->findScreen(tag);
        const bool keep = (entry != nullptr) && entry->allowedWhileIncapacitated && (pauseBelow || !entry->isPauseFamily);
        if(!keep){
            toClose.Add(tag);
        }
    }

    for(int32 index = 0; index < toClose.Num(); index++){
        closeScreen(toClose[index]);
    }
}

// ---------------------------------------------------------------------------
// Mode: one input mode, switched with Enhanced Input mapping contexts (Phase 5)
// ---------------------------------------------------------------------------

// Priority (B17 3.3): Loading, then Scene, then the Chat entry (an exception: Menu mode even in a dialogue),
// then Dialogue, then an overlay with buttons, then the top of the Screen stack, then Build or Gameplay.
E_UIInputMode ULocalUIManager::pickInputMode(bool loading, bool scene, bool chatOpen, bool dialogue, bool inputOverlay, bool hasTop, E_UIInputMode topMode, bool build){
    if(loading){
        return E_UIInputMode::Loading;
    }
    if(scene){
        return E_UIInputMode::Scene;
    }
    if(chatOpen){
        return E_UIInputMode::Menu;
    }
    if(dialogue){
        return E_UIInputMode::Dialogue;
    }
    if(inputOverlay){
        return E_UIInputMode::Screen;
    }
    if(hasTop){
        return topMode;
    }
    return build ? E_UIInputMode::Build : E_UIInputMode::Gameplay;
}

E_UIInputMode ULocalUIManager::computeMode() const{
    bool hasTop = false;
    E_UIInputMode topMode = E_UIInputMode::Gameplay;
    if(topScreenTag.IsValid()){
        const UDA_UIScreenRegistry* registry = getRegistry();
        const FS_UIScreenEntry* entry = (registry != nullptr) ? registry->findScreen(topScreenTag) : nullptr;
        if(entry != nullptr){
            hasTop = true;
            topMode = entry->inputMode;
        }
    }
    return pickInputMode(
        loadingActive,
        sceneActive,
        screenOrder.Contains(T_UI_Screen_ChatEntry.GetTag()),
        dialogueActive,
        inputOverlayOrder.Num() > 0,
        hasTop,
        topMode,
        buildToolActive);
}

void ULocalUIManager::removeAppliedContexts(){
    UEnhancedInputLocalPlayerSubsystem* input = getInputSubsystem();
    if(input != nullptr){
        for(int32 index = 0; index < appliedContexts.Num(); index++){
            if(appliedContexts[index].IsValid()){
                input->RemoveMappingContext(appliedContexts[index].Get());
            }
        }
    }
    appliedContexts.Reset();
}

void ULocalUIManager::applyMode(E_UIInputMode newMode){
    // The first call after a new layout is attached must still add the contexts even when the mode did
    // not change. If held keys stick after a mode change, switch to adding and removing only the
    // difference between the old and the new sets.
    if(newMode == currentMode && appliedContexts.Num() > 0){
        return;
    }

    const UDA_UIConfig* config = getConfig();
    UEnhancedInputLocalPlayerSubsystem* input = getInputSubsystem();
    if(config == nullptr || input == nullptr){
        currentMode = newMode;
        return;
    }

    removeAppliedContexts();

    if(newMode != E_UIInputMode::Scene && newMode != E_UIInputMode::Loading){
        for(int32 index = 0; index < config->alwaysOnContexts.Num(); index++){
            UInputMappingContext* context = config->alwaysOnContexts[index].LoadSynchronous();
            if(context != nullptr){
                input->AddMappingContext(context, config->mappingContextPriority);
                appliedContexts.Add(context);
            }
        }
    }

    const FS_UIModeContexts* set = config->contextsByMode.Find(newMode);
    if(set != nullptr){
        for(int32 index = 0; index < set->contexts.Num(); index++){
            UInputMappingContext* context = set->contexts[index].LoadSynchronous();
            if(context != nullptr){
                input->AddMappingContext(context, config->mappingContextPriority);
                appliedContexts.Add(context);
            }
        }
    }

    if(newMode != currentMode){
        currentMode = newMode;
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] Input mode changed to %d"), *getRoleName(), static_cast<int32>(newMode));

        // Common UI shows the cursor for a screen and does not hide it again when the last screen closes.
        // In the two modes where the player controls the character, put the cursor away and give input back to the game.
        if(newMode == E_UIInputMode::Gameplay || newMode == E_UIInputMode::Build){
            ULocalPlayer* localPlayer = getOwningLocalPlayer();
            APlayerController* controller = localPlayer != nullptr ? localPlayer->GetPlayerController(localPlayer->GetWorld()) : nullptr;
            if(controller != nullptr){
                controller->SetShowMouseCursor(false);
                controller->SetInputMode(FInputModeGameOnly());
            }
        }

        // Build feedback shows only in Build mode (Step 8.4).
        if(hudRoot.IsValid()){
            hudRoot->setElementActive(T_UI_HUD_BuildFeedback, newMode == E_UIInputMode::Build);
        }
        onInputModeChanged.Broadcast(newMode);
    }
}

void ULocalUIManager::refreshTop(){
    // Drop entries whose widget has gone (for example after a level change).
    for(int32 index = screenOrder.Num() - 1; index >= 0; index--){
        TWeakObjectPtr<UCommonActivatableWidget>* found = openWidgets.Find(screenOrder[index]);
        if(found == nullptr || !found->IsValid()){
            openWidgets.Remove(screenOrder[index]);
            screenOrder.RemoveAt(index);
        }
    }
    for(int32 index = inputOverlayOrder.Num() - 1; index >= 0; index--){
        TWeakObjectPtr<UCommonActivatableWidget>* found = openWidgets.Find(inputOverlayOrder[index]);
        if(found == nullptr || !found->IsValid()){
            inputOverlayOrder.RemoveAt(index);
        }
    }

    FGameplayTag newTop = (screenOrder.Num() > 0) ? screenOrder.Last() : FGameplayTag();
    if(newTop != topScreenTag){
        topScreenTag = newTop;
        onTopScreenChanged.Broadcast(topScreenTag);
    }

    // The HUD hides while the field tablet is up on any page, while a scene plays and while the loading cover is up
    // (B17 3.5, 3.9; v5, D-110). The prompt hides while any Screen-stack screen is open or a scene plays.
    if(hudRoot.IsValid()){
        hudRoot->setHiddenByContext(isTabletOpen() || sceneActive || loadingActive);
        hudRoot->setPromptSuppressed(screenOrder.Num() > 0 || sceneActive);
        hudRoot->setChatEntryOpen(screenOrder.Contains(T_UI_Screen_ChatEntry.GetTag()));
    }

    updatePause();
    applyMode(computeMode());
    drawDebug();
}

// B17 3.5: in single player the pause menu pauses the world (the only pause); in co-op the world keeps running.
// v5: the pause menu is the Settings page of the tablet, so the world pauses only while that page is shown (isPauseOpen).
// Doc B20 Step 20: "single player" is the answer of the session, not the net mode: a co-op host is a listen server, a guest is a client.
void ULocalUIManager::updatePause(){
    ULocalPlayer* localPlayer = getOwningLocalPlayer();
    UWorld* world = (localPlayer != nullptr) ? localPlayer->GetWorld() : nullptr;
    if(world == nullptr){
        return;
    }

    const USessionSubsystem* session = USessionSubsystem::get(world);
    const bool isSinglePlayer = session == nullptr || !session->isCoopSession();
    const bool shouldPause = isPauseOpen() && isSinglePlayer;
    if(shouldPause != singlePlayerPaused){
        singlePlayerPaused = shouldPause;
        UGameplayStatics::SetGamePaused(world, shouldPause);
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] World paused: %d"), *getRoleName(), shouldPause ? 1 : 0);
    }
}

// ---------------------------------------------------------------------------
// Keys (Step 5.5)
// ---------------------------------------------------------------------------

// "The open key of a screen that is not on top does nothing, and Back pops only the top" (B17 3.2).
// Keys are not read in a scene or a loading cover (B17 3.3).
void ULocalUIManager::toggleByKey(FGameplayTag screenTag){
    if(loadingActive || sceneActive){
        return;
    }

    // Behind the Main Menu the Pause, Bag, Map and Chat keys do nothing.
    if(isScreenOpen(T_UI_Screen_MainMenu)){
        return;
    }

    if(isScreenOpen(screenTag)){
        if(topScreenTag == screenTag){
            closeScreen(screenTag);
        }
        return;
    }

    FGameplayTag refusal;
    if(!openScreen(screenTag, FGuid(), refusal) && refusal.IsValid()){
        FS_UINoticeRequest request;
        request.kind = E_UINoticeKind::Refusal;
        request.reasonTag = refusal;
        queueNotice(request);
    }
}

void ULocalUIManager::pauseKeyPressed(){
    noteInputActivity();
    // The pause key is not read during the sleep fade (B17 3.9, D11).
    if(sleepSkipActive){
        return;
    }
    toggleTabletByKey(E_TabletPage::Settings);
}

void ULocalUIManager::bagKeyPressed(){
    noteInputActivity();
    if(loadingActive || sceneActive){
        return;
    }
    if(isScreenOpen(T_UI_Screen_Bag)){
        toggleByKey(T_UI_Screen_Bag);
        return;
    }

    FGameplayTag reason;
    if(!UBagOpenCheck::canOpenBag(getLocalCharacter(), false, reason)){
        if(reason.IsValid()){
            showRefusal(reason);
        }
        return;
    }
    toggleByKey(T_UI_Screen_Bag);
}

void ULocalUIManager::mapKeyPressed(){
    noteInputActivity();
    toggleTabletByKey(E_TabletPage::Map);
}

void ULocalUIManager::blueprintsKeyPressed(){
    noteInputActivity();
    toggleTabletByKey(E_TabletPage::Blueprints);
}

bool ULocalUIManager::isTabletOpen() const{
    return screenOrder.Contains(T_UI_Screen_Tablet.GetTag());
}

// ---- Tablet rules (pure, no world) ----
bool ULocalUIManager::isTabletPageAllowed(E_TabletPage page, bool incapacitatedNow){
    return !incapacitatedNow || page == E_TabletPage::Settings;
}

bool ULocalUIManager::isPausePage(bool tabletOpen, E_TabletPage page){
    return tabletOpen && page == E_TabletPage::Settings;
}

E_TabletKeyAction ULocalUIManager::pickTabletKeyAction(bool tabletOpen, E_TabletPage shownPage, E_TabletPage pressedPage, bool tabletOnTop, bool chatOpen){
    if(chatOpen){
        return E_TabletKeyAction::Ignore;
    }
    if(!tabletOpen){
        return E_TabletKeyAction::OpenOrSwitch;
    }
    // B17 3.2: the open key of a screen that is not on top does nothing.
    if(!tabletOnTop){
        return E_TabletKeyAction::Ignore;
    }
    return (shownPage == pressedPage) ? E_TabletKeyAction::Lower : E_TabletKeyAction::OpenOrSwitch;
}
// ---- end of the tablet rules ----

// One key per page. The key of the page that is up lowers the tablet; another page's key switches the page.
void ULocalUIManager::toggleTabletByKey(E_TabletPage page){
    if(loadingActive || sceneActive){
        return;
    }

    // Behind the Main Menu the tablet keys do nothing.
    if(isScreenOpen(T_UI_Screen_MainMenu)){
        return;
    }

    const E_TabletKeyAction action = pickTabletKeyAction(
        isTabletOpen(),
        tabletPage,
        page,
        topScreenTag == T_UI_Screen_Tablet.GetTag(),
        screenOrder.Contains(T_UI_Screen_ChatEntry.GetTag()));

    if(action == E_TabletKeyAction::Lower){
        closeScreen(T_UI_Screen_Tablet);
    }else if(action == E_TabletKeyAction::OpenOrSwitch){
        openTabletPage(page);
    }
}

// The one place for a condition on a tablet page. D-107 (does the tablet need the Map item or a bag) is open:
// build with no check, and add it here only when the designer answers.
bool ULocalUIManager::canOpenTabletPage(E_TabletPage page, FGameplayTag& reason) const{
    reason = FGameplayTag();
    return true;
}

bool ULocalUIManager::openTabletPage(E_TabletPage page){
    // While Downed, Restrained, Arriving or dead only the Settings page is allowed (Step 9.1).
    if(!isTabletPageAllowed(page, incapacitated)){
        showRefusal(T_Reason_UI_TabletPageBlocked.GetTag());
        return false;
    }

    FGameplayTag reason;
    if(!canOpenTabletPage(page, reason)){
        if(reason.IsValid()){
            showRefusal(reason);
        }
        return false;
    }

    const bool wasOpen = isTabletOpen();
    const E_TabletPage previousPage = tabletPage;
    // The page is stored before the screen opens, so the widget reads the right page when it activates.
    tabletPage = page;

    if(!wasOpen){
        FGameplayTag refusal;
        if(!openScreen(T_UI_Screen_Tablet, FGuid(), refusal)){
            tabletPage = previousPage;
            if(refusal.IsValid()){
                showRefusal(refusal);
            }
            return false;
        }
    }else if(previousPage != page){
        // Switching from Settings to another page resumes the world; switching to Settings pauses it again.
        refreshTop();
    }

    if(!wasOpen || previousPage != page){
        onTabletPageChanged.Broadcast(page);
    }
    return true;
}

void ULocalUIManager::chatKeyPressed(){
    noteInputActivity();
    // Offline there is no chat (B17 3.11): the key is not read.
    ULocalPlayer* localPlayer = getOwningLocalPlayer();
    UWorld* world = (localPlayer != nullptr) ? localPlayer->GetWorld() : nullptr;
    if(world == nullptr || world->GetNetMode() == NM_Standalone){
        return;
    }
    toggleByKey(T_UI_Screen_ChatEntry);
}

// ---------------------------------------------------------------------------
// Owner states (Step 5.7, 9.1, 9.2)
// ---------------------------------------------------------------------------

void ULocalUIManager::setSceneActive(bool active){
    sceneActive = active;
    if(active){
        // A scene start closes the pause menu, its screens and the chat entry. They are not reopened.
        closeAllScreensForScene();
    }
    refreshTop();
}

void ULocalUIManager::setLoadingActive(bool active){
    loadingActive = active;
    if(active){
        closeAllScreensForScene();
    }
    refreshTop();
}

void ULocalUIManager::setDialogueActive(bool active){
    dialogueActive = active;
    refreshTop();
}

void ULocalUIManager::setBuildToolActive(bool active){
    buildToolActive = active;
    refreshTop();
}

void ULocalUIManager::setIncapacitated(bool active){
    if(incapacitated == active){
        return;
    }
    incapacitated = active;
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Incapacitated: %d"), *getRoleName(), active ? 1 : 0);
    if(active){
        closeScreensForIncapacitation();
    }
    refreshTop();
}

void ULocalUIManager::setSleepSkipActive(bool active){
    sleepSkipActive = active;
}

// ---------------------------------------------------------------------------
// HUD (Step 7.4) and the hand-over (Step 12.4)
// ---------------------------------------------------------------------------

void ULocalUIManager::showHud(){
    if(hudRoot.IsValid()){
        return;
    }
    const UDA_UIConfig* config = getConfig();
    if(config == nullptr){
        return;
    }
    TSubclassOf<UHUDRootWidget> hudClass = config->hudRootClass.LoadSynchronous();
    UCommonActivatableWidget* widget = pushToLayer(E_UILayer::Hud, hudClass);
    hudRoot = Cast<UHUDRootWidget>(widget);
    if(!hudRoot.IsValid()){
        return;
    }

    // The Hide HUD setting hides only the five elements, not the prompt, the overlays or the chat.
    hudRoot->setHiddenBySetting(readHideHudSetting());
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] HUD shown"), *getRoleName());

    // Step 7.4: a Peaceful option that switched hunger or thirst off hides that meter (Doc B13). "True" is the
    // neutral value of FS_PeacefulOptions (the meter behaves like the normal game), so false means off.
    // Read once when the HUD is built; a change in the middle of a session shows at the next HUD build.
    const UDifficultySubsystem* difficulty = UDifficultySubsystem::get(hudRoot.Get());
    if(difficulty != nullptr){
        const FS_PeacefulOptions peaceful = difficulty->getPeacefulOptions();
        hudRoot->setMeterOff(T_UI_HUD_Hunger, !peaceful.hunger);
        hudRoot->setMeterOff(T_UI_HUD_Thirst, !peaceful.thirst);
    }
    refreshTop();
}

void ULocalUIManager::removeHud(){
    if(hudRoot.IsValid() && layout.IsValid()){
        layout->removeFromLayer(E_UILayer::Hud, hudRoot.Get());
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] HUD removed"), *getRoleName());
    }
    hudRoot.Reset();
}

UHUDRootWidget* ULocalUIManager::getHudRoot() const{
    return hudRoot.Get();
}

bool ULocalUIManager::readHideHudSetting() const{
    const UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    if(settings == nullptr){
        return false;
    }
    return settings->getValue(E_SettingsValue::HideHud) > 0.5f;
}

void ULocalUIManager::onReadyForGameplay(){
    // After the cover is gone (B16 OnLoadingFinished): close every Menu-layer screen and any Options
    // screen opened from the menu, then show the HUD. Menu-only art is released with its screens.
    const UDA_UIScreenRegistry* registry = getRegistry();
    TArray<FGameplayTag> toClose;
    for(int32 index = 0; index < screenOrder.Num(); index++){
        const FGameplayTag tag = screenOrder[index];
        const FS_UIScreenEntry* entry = (registry != nullptr) ? registry->findScreen(tag) : nullptr;
        if((entry != nullptr && entry->layer == E_UILayer::Menu) || tag == T_UI_Screen_Options){
            toClose.Add(tag);
        }
    }
    for(int32 index = toClose.Num() - 1; index >= 0; index--){
        closeScreen(toClose[index]);
    }

    showHud();
    refreshTop();
}

void ULocalUIManager::onLoadStarted(){
    removeHud();
    refreshTop();
}

// ---------------------------------------------------------------------------
// Text (Step 6.1)
// ---------------------------------------------------------------------------

FText ULocalUIManager::resolveText(FName textKey) const{
    UGameInstance* gameInstance = getGameInstance();
    ULocalizationService* localization = gameInstance != nullptr ? gameInstance->GetSubsystem<ULocalizationService>() : nullptr;
    if(localization != nullptr){
        return localization->getText(textKey);
    }
    return FText::FromString(FString::Printf(TEXT("[%s]"), *textKey.ToString()));
}

FText ULocalUIManager::resolveReason(FGameplayTag reasonTag) const{
    UGameInstance* gameInstance = getGameInstance();
    ULocalizationService* localization = gameInstance != nullptr ? gameInstance->GetSubsystem<ULocalizationService>() : nullptr;
    if(localization != nullptr){
        return localization->getReasonText(reasonTag);
    }
    return FText::FromString(FString::Printf(TEXT("[%s]"), *reasonTag.ToString()));
}

// ---------------------------------------------------------------------------
// The notice queue (Step 6.3, B17 3.8). All numbers are data in DA_UIConfig.
// ---------------------------------------------------------------------------

int32 ULocalUIManager::getNoticeOrder(E_UINoticeKind kind) const{
    const UDA_UIConfig* config = getConfig();
    if(config != nullptr){
        const int32* found = config->noticeOrderByKind.Find(kind);
        if(found != nullptr){
            return *found;
        }
    }
    return static_cast<int32>(kind);
}

// When the queue is full, drop the waiting line with the highest order number that is not a failed save.
int32 ULocalUIManager::pickNoticeToDrop(const TArray<E_UINoticeKind>& waiting, const TMap<E_UINoticeKind, int32>& orderByKind){
    int32 dropIndex = -1;
    int32 dropOrder = -1;
    for(int32 index = 0; index < waiting.Num(); index++){
        if(waiting[index] == E_UINoticeKind::SaveFailed){
            continue;
        }
        const int32* found = orderByKind.Find(waiting[index]);
        const int32 order = (found != nullptr) ? *found : static_cast<int32>(waiting[index]);
        if(order >= dropOrder){
            dropOrder = order;
            dropIndex = index;
        }
    }
    return dropIndex;
}

void ULocalUIManager::showRefusal(FGameplayTag reasonTag){
    FS_UINoticeRequest request;
    request.kind = E_UINoticeKind::Refusal;
    request.reasonTag = reasonTag;
    queueNotice(request);
}

void ULocalUIManager::queueNotice(const FS_UINoticeRequest& request){
    const UDA_UIConfig* config = getConfig();
    const int32 maxLength = (config != nullptr) ? config->noticeQueueLength : 8;
    const double mergeWindow = (config != nullptr) ? config->noticeMergeWindowSeconds : 0.5;

    // Events that arrive together with the same kind and key make one line with a count.
    if(noticeShowing && currentNotice.kind == request.kind && currentNotice.textKey == request.textKey && currentNotice.reasonTag == request.reasonTag){
        // The real clock on purpose: a notice is presentation, not a game timer (Doc02 19.4).
        if(FPlatformTime::Seconds() - currentNoticeShownAt <= mergeWindow){
            currentNotice.count += request.count;
            onNoticeShown.Broadcast(buildNoticeText(currentNotice));
            return;
        }
    }

    for(int32 index = 0; index < noticeQueue.Num(); index++){
        FS_UINoticeRequest& waiting = noticeQueue[index];
        if(waiting.kind == request.kind && waiting.textKey == request.textKey && waiting.reasonTag == request.reasonTag){
            waiting.count += request.count;
            return;
        }
    }

    // Order: failures first. Insert after every line that is not later in the order.
    int32 insertAt = noticeQueue.Num();
    for(int32 index = 0; index < noticeQueue.Num(); index++){
        if(getNoticeOrder(request.kind) < getNoticeOrder(noticeQueue[index].kind)){
            insertAt = index;
            break;
        }
    }
    noticeQueue.Insert(request, insertAt);

    while(noticeQueue.Num() > maxLength){
        TArray<E_UINoticeKind> kinds;
        for(int32 index = 0; index < noticeQueue.Num(); index++){
            kinds.Add(noticeQueue[index].kind);
        }
        const TMap<E_UINoticeKind, int32> emptyOrder;
        const int32 dropIndex = pickNoticeToDrop(kinds, (config != nullptr) ? config->noticeOrderByKind : emptyOrder);
        if(dropIndex < 0){
            break;
        }
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] Notice dropped: kind %d, queue full"), *getRoleName(), static_cast<int32>(noticeQueue[dropIndex].kind));
        noticeQueue.RemoveAt(dropIndex);
    }

    if(!noticeShowing){
        showNextNotice();
    }
}

FText ULocalUIManager::buildNoticeText(const FS_UINoticeRequest& request) const{
    if(request.kind == E_UINoticeKind::Refusal){
        return resolveReason(request.reasonTag);
    }
    // OWNER WIRING: a count above 1 chooses the plural key of Doc R10 (UI.Notice.ItemsDidNotFit,
    // UI.Notice.UnlockedMany). Until R10's plural helper exists the line shows the single key.
    return resolveText(request.textKey);
}

bool ULocalUIManager::onNoticeTick(float deltaTime){
    // One shot: the handle is cleared first so showNextNotice can arm the next line.
    noticeTickerHandle.Reset();
    showNextNotice();
    return false;
}

void ULocalUIManager::showNextNotice(){
    if(noticeQueue.Num() == 0){
        noticeShowing = false;
        onNoticeCleared.Broadcast();
        drawDebug();
        return;
    }

    currentNotice = noticeQueue[0];
    noticeQueue.RemoveAt(0);
    noticeShowing = true;
    currentNoticeShownAt = FPlatformTime::Seconds();
    onNoticeShown.Broadcast(buildNoticeText(currentNotice));
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Notice shown: kind %d, key %s, reason %s"), *getRoleName(), static_cast<int32>(currentNotice.kind), *currentNotice.textKey.ToString(), *currentNotice.reasonTag.ToString());
    drawDebug();

    // GUIDE DEVIATION: the guide uses the game instance's timer manager. World timers do not run while the
    // world is paused, and the pause menu pauses the world in single player, so a notice shown there would
    // never end. The core ticker runs on real time and survives both the pause and a map change.
    const UDA_UIConfig* config = getConfig();
    const float seconds = (config != nullptr) ? config->noticeSeconds : 2.5f;
    if(noticeTickerHandle.IsValid()){
        FTSTicker::GetCoreTicker().RemoveTicker(noticeTickerHandle);
    }
    noticeTickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ULocalUIManager::onNoticeTick), seconds);
}

// ---------------------------------------------------------------------------
// The generic confirm overlay (Step 13.7)
// ---------------------------------------------------------------------------

void ULocalUIManager::handleShowConfirmRequest(FGameplayTag channel, const FS_UIShowConfirmMessage& message){
    pendingConfirms.Add(message);
    if(isScreenOpen(T_UI_Screen_Confirm)){
        return;
    }

    FGameplayTag refusal;
    if(!openScreen(T_UI_Screen_Confirm, FGuid(), refusal)){
        // The overlay could not open (no widget class, no layout). Answer with the default button, so a
        // risky change reverts and no caller waits for ever.
        TArray<FS_UIShowConfirmMessage> stuck = pendingConfirms;
        pendingConfirms.Reset();
        answerConfirmsUnopened(stuck);
    }
}

bool ULocalUIManager::takeNextConfirm(FS_UIShowConfirmMessage& outMessage){
    if(pendingConfirms.Num() == 0){
        return false;
    }
    outMessage = pendingConfirms[0];
    pendingConfirms.RemoveAt(0);
    return true;
}

void ULocalUIManager::broadcastConfirmAnswer(int32 requestId, int32 buttonIndex, bool timedOut) const{
    UGameInstance* gameInstance = getGameInstance();
    UGameplayMessageSubsystem* router = (gameInstance != nullptr) ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
    if(router == nullptr){
        return;
    }
    FS_UIConfirmAnsweredMessage answer;
    answer.requestId = requestId;
    answer.buttonIndex = buttonIndex;
    answer.timedOut = timedOut;
    router->BroadcastMessage(T_UI_Confirm_Answered, answer);
}

void ULocalUIManager::answerConfirmsUnopened(const TArray<FS_UIShowConfirmMessage>& messages) const{
    for(int32 index = 0; index < messages.Num(); index++){
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] Confirm %d was not shown: answered with the default button"), *getRoleName(), messages[index].requestId);
        broadcastConfirmAnswer(messages[index].requestId, messages[index].defaultButtonIndex, true);
    }
}

// ---------------------------------------------------------------------------
// Debug view (Step 14.3): redrawn only when the manager changes state, no tick
// ---------------------------------------------------------------------------

TArray<E_UINoticeKind> ULocalUIManager::getWaitingNoticeKinds() const{
    TArray<E_UINoticeKind> kinds;
    for(int32 index = 0; index < noticeQueue.Num(); index++){
        kinds.Add(noticeQueue[index].kind);
    }
    return kinds;
}

FString ULocalUIManager::describeState() const{
#if !UE_BUILD_SHIPPING
    FString text;
    text += FString::Printf(TEXT("UI [%s]  mode %d  top %s\n"), *getRoleName(), static_cast<int32>(currentMode), *topScreenTag.ToString());
    text += TEXT("screens: ");
    for(int32 index = 0; index < screenOrder.Num(); index++){
        text += screenOrder[index].ToString() + TEXT(" ");
    }
    text += TEXT("\ninput overlays: ");
    for(int32 index = 0; index < inputOverlayOrder.Num(); index++){
        text += inputOverlayOrder[index].ToString() + TEXT(" ");
    }
    text += FString::Printf(TEXT("\ntablet %d  page %d"), isTabletOpen() ? 1 : 0, static_cast<int32>(tabletPage));
    text += FString::Printf(TEXT("\npaused %d  incapacitated %d  scene %d  loading %d  dialogue %d  build %d  sleepSkip %d\n"),
        singlePlayerPaused ? 1 : 0, incapacitated ? 1 : 0, sceneActive ? 1 : 0, loadingActive ? 1 : 0,
        dialogueActive ? 1 : 0, buildToolActive ? 1 : 0, sleepSkipActive ? 1 : 0);
    text += FString::Printf(TEXT("notices waiting %d  showing %d  confirms waiting %d  hud %d"),
        noticeQueue.Num(), noticeShowing ? 1 : 0, pendingConfirms.Num(), hudRoot.IsValid() ? 1 : 0);
    return text;
#else
    return FString();
#endif
}

void ULocalUIManager::drawDebug() const{
#if !UE_BUILD_SHIPPING
    if(GEngine == nullptr){
        return;
    }
    if(debugUiVariable.GetValueOnGameThread() > 0){
        GEngine->AddOnScreenDebugMessage(debugUiMessageKey, 600.0f, FColor::Cyan, describeState());
    }else{
        GEngine->RemoveOnScreenDebugMessage(debugUiMessageKey);
    }
#endif
}