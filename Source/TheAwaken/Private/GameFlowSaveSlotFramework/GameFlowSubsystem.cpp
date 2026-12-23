// Private/GameFlowSaveSlotFramework/GameFlowSubsystem.cpp
#include "GameFlowSaveSlotFramework/GameFlowSubsystem.h"
#include "GameFlowSaveSlotFramework/AwakenGameFlowSettings.h"
#include "GameFlowSaveSlotFramework/GameFlowRestoreOrder.h"
#include "GameFlowSaveSlotFramework/GameFlowSafeSpot.h"
#include "GameFlowSaveSlotFramework/GameFlowPositionSaveParticipant.h"
#include "GameFlowSaveSlotFramework/02Tags/T_GameFlowSaveSlotFramework.h"
#include "SaveFramework/SaveSubsystem.h"
#include "SessionHandshakeFramework/SessionHandshakeSubsystem.h"
#include "SaveFramework/02Tags/T_SaveFramework.h"
#include "SaveFramework/03Interfaces/BPI_SavePlayerSubject.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "TimeFramework/TimeSubsystem.h"
#include "WeatherFramework/WeatherSubsystem.h"
#include "ProgressionFramework/ProgressionComponent.h"
#include "GameFrameworkClassTable/AwakenGameMode.h"
#include "GameFramework/GameplayMessageSubsystem.h"   // GameplayMessageRuntime plugin
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Misc/ScopeExit.h"
#include "Kismet/GameplayStatics.h"

#include "CheckpointRespawnFramework/CheckpointSubsystem.h"   // Doc B02 guide CP3.2
#include "LoadingScreenFramework/LoadingScreenSubsystem.h"   // SIM-LOAD-001: Doc B16 shows the cover
#include "LoadingScreenFramework/02Tags/T_LoadingScreenFramework.h"
#include "ItemInventoryFramework/UBFL_InventoryBag.h"   // K5: a new character gets its bag and starting kit
#include "EquipmentFramework/UEquipmentComponent.h"

#if !UE_BUILD_SHIPPING
#include "Components/BoxComponent.h"
#include "HAL/IConsoleManager.h"
#endif

DEFINE_LOG_CATEGORY(LogAwakenGameFlow);

#if !UE_BUILD_SHIPPING
// Non-shipping only. Lets you press Play in the game level with no slot, as you do today (Step 13.2). 0 = a strict flow: no slot means no game.
static TAutoConsoleVariable<int32> cvarDevNewWorldWithoutSlot(
    TEXT("Awaken.GameFlow.DevNewWorldWithoutSlot"), 1,
    TEXT("Non-shipping: a game level opened with no slot starts a new world with no slot, as before Doc B06 existed. Saving then refuses with NoActiveSlot."));

// Non-shipping only. The situation most likely to break a restore (R13 3.11): the saved spot is blocked. 1 = at the next player restore a solid box
// appears on the saved spot, so the ladder has to fall back to the nearest Save Point or the game start.
static TAutoConsoleVariable<int32> cvarDevBlockSavedSpot(
    TEXT("Awaken.GameFlow.DevBlockSavedSpot"), 0,
    TEXT("Non-shipping: 1 = a solid box is placed on a returning player's saved spot before it is tested."));

namespace{
    void spawnDevBlocker(UWorld* world, const FVector& location){
        AActor* blocker = world != nullptr ? world->SpawnActor<AActor>(location, FRotator::ZeroRotator) : nullptr;
        if(blocker == nullptr){
            return;
        }
        UBoxComponent* box = NewObject<UBoxComponent>(blocker);
        box->SetBoxExtent(FVector(100.0, 100.0, 250.0));   // tall enough to contain the trace start of the ground test
        box->SetCollisionProfileName(TEXT("BlockAll"));
        blocker->SetRootComponent(box);
        box->RegisterComponent();
        box->SetWorldLocation(location);
        UE_LOG(LogAwakenGameFlow, Warning, TEXT("DevBlockSavedSpot: a solid box was placed at %s."), *location.ToString());
    }
}
#endif

void UGameFlowSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    // The three services B06 calls on every load exist before B06 does (same pattern as USaveSubsystem::Initialize).
    collection.InitializeDependency<UGameplayMessageSubsystem>();
    collection.InitializeDependency<USaveSubsystem>();
    collection.InitializeDependency<UDifficultySubsystem>();
    registerLoadingListeners();
}

void UGameFlowSubsystem::Deinitialize(){
    unregisterLoadingListeners();
    FTSTicker::GetCoreTicker().RemoveTicker(saveIdleTicker);
    FTSTicker::GetCoreTicker().RemoveTicker(deferredTicker);
    saveIdleTicker.Reset();
    deferredTicker.Reset();
    Super::Deinitialize();
}

// ---- Authority, services, messages -----------------------------------------------------------------------------------

bool UGameFlowSubsystem::isHostOrOffline() const{
    const UWorld* world = GetGameInstance() != nullptr ? GetGameInstance()->GetWorld() : nullptr;
    return world != nullptr && world->GetNetMode() != NM_Client;   // Doc00 5.1: offline = local authority
}

USaveSubsystem* UGameFlowSubsystem::getSave() const{
    UGameInstance* gameInstance = GetGameInstance();
    return gameInstance != nullptr ? gameInstance->GetSubsystem<USaveSubsystem>() : nullptr;
}

UDifficultySubsystem* UGameFlowSubsystem::getDifficulty() const{
    UGameInstance* gameInstance = GetGameInstance();
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UDifficultySubsystem>() : nullptr;
}

UGameplayMessageSubsystem* UGameFlowSubsystem::getMessages() const{
    // Through the game instance, not UGameplayMessageSubsystem::Get(this): that needs a world, and a message can be raised in the middle of a level travel.
    UGameInstance* gameInstance = GetGameInstance();
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
}

// One raise function per channel, each with its own payload struct (decision D10). All are local on every machine (Doc02 19.2).
void UGameFlowSubsystem::raiseLoadStarted() const{
    UGameplayMessageSubsystem* messages = getMessages();
    if(messages == nullptr){
        return;
    }
    FS_GameFlowLoadStartedMessage message;
    message.slotName = activeSlot.slotName;
    message.isReload = loadIsReload;
    messages->BroadcastMessage(T_GameFlow_LoadStarted, message);
}

void UGameFlowSubsystem::raiseLoadCompleted() const{
    UGameplayMessageSubsystem* messages = getMessages();
    if(messages == nullptr){
        return;
    }
    FS_GameFlowLoadCompletedMessage message;
    message.slotName = activeSlot.slotName;
    message.usedBackup = usedBackup;
    messages->BroadcastMessage(T_GameFlow_LoadCompleted, message);
}

void UGameFlowSubsystem::raiseReadyForGameplay() const{
    if(UGameplayMessageSubsystem* messages = getMessages()){
        messages->BroadcastMessage(T_GameFlow_ReadyForGameplay, FS_GameFlowEmptyMessage());
    }
}

void UGameFlowSubsystem::raiseWorldRestored(){
    // Local on the host. A guest raises the same tag where Loading.Gate.WorldStateReceived opens: USessionSubsystem::tickWorldState calls this function (Doc B20 3.4 step 7).
    if(UGameplayMessageSubsystem* messages = getMessages()){
        messages->BroadcastMessage(T_GameFlow_WorldRestored, FS_GameFlowEmptyMessage());
    }
    addTrace(TEXT("WorldRestored"));
}

void UGameFlowSubsystem::raiseLoadFailed(const FGameplayTag& reason) const{
    UGameplayMessageSubsystem* messages = getMessages();
    if(messages == nullptr){
        return;
    }
    FS_GameFlowLoadFailedMessage message;
    message.slotName = activeSlot.slotName;
    message.failReasonTag = reason;
    messages->BroadcastMessage(T_GameFlow_LoadFailed, message);
}

void UGameFlowSubsystem::setState(E_GameFlowState newState){
    if(state == newState){
        return;
    }
    const E_GameFlowState oldState = state;
    state = newState;
    UE_LOG(LogAwakenGameFlow, Log, TEXT("State: %s -> %s"), *UEnum::GetValueAsString(oldState), *UEnum::GetValueAsString(newState));
    onStateChanged.Broadcast(oldState, newState);
}

void UGameFlowSubsystem::addTrace(const FString& entry){
    loadTrace.Add(entry);
}

#if !UE_BUILD_SHIPPING
void UGameFlowSubsystem::setDevFailStep(const FString& stepNumber){
    devFailStep = stepNumber;
    UE_LOG(LogAwakenGameFlow, Log, TEXT("DevFailStep: %s"), stepNumber.IsEmpty() ? TEXT("off") : *stepNumber);
}
#endif

// ---- Commands (Doc B06 4.1) ------------------------------------------------------------------------------------------

void UGameFlowSubsystem::selectSaveSlot(const FString& slotName){
    // 3.1: a player backing out of the slot screen has triggered nothing irreversible.
    selectedSlotName = slotName;
}

FS_GameFlowResult UGameFlowSubsystem::checkCanBegin() const{
    if(!isHostOrOffline()){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_NotAuthority);
    }
    // Only from the Main Menu. A second command during a load, or from inside the game, is refused.
    if(state != E_GameFlowState::MainMenu){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_Busy);
    }
    return FS_GameFlowResult::ok();
}

FS_GameFlowResult UGameFlowSubsystem::startNewGame(const FString& slotName, const FS_NewGameSettings& settings){
    const FS_GameFlowResult guard = checkCanBegin();
    if(!guard.success){
        return guard;
    }
    USaveSubsystem* save = getSave();

    // 3.4 step 2 (designer-approved, S1-F06): a new game is accepted only for a slot with no files.
    // To reuse an occupied slot the player deletes it first (deleteSlot, after a confirmation that names the slot).
    if(save->slotHasFiles(slotName)){
        return FS_GameFlowResult::fail(T_Save_FailReason_SlotNotEmpty);
    }
    const FS_SaveResult begun = save->beginNewWorld(slotName);   // also checks the slot name and that no write is running
    if(!begun.success){
        return FS_GameFlowResult::fail(begun.failReasonTag);
    }

    selectedSlotName = slotName;
    activeSlot.slotName = slotName;
    activeSlot.isNewGame = true;
    newGameSettings = settings;
    newGameSettingsSlot = slotName;
    beginLoad(false);
    return beginLevelTransition();   // nothing to read: the slot is empty
}

FS_GameFlowResult UGameFlowSubsystem::continueGame(const FString& slotName){
    const FS_GameFlowResult guard = checkCanBegin();
    if(!guard.success){
        return guard;
    }

    // Decision D1. Nothing is read yet. The cover goes up first; the blocking read of the slot comes a moment later (readSlotThenTravel),
    // so the player sees the cover instead of a frozen menu. A slot that cannot be read ends in GameFlow.LoadFailed, not in a refusal here.
    selectedSlotName = slotName;
    activeSlot.slotName = slotName;
    activeSlot.isNewGame = false;   // decided after the read
    beginLoad(false);
    runAfterCoverLead([this](){
        readSlotThenTravel(false);   // the level is still the menu
    });
    return FS_GameFlowResult::ok();
}

FS_GameFlowResult UGameFlowSubsystem::requestReloadCurrentSlot(){
    if(!isHostOrOffline()){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_NotAuthority);
    }
    if(activeSlot.slotName.IsEmpty()){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_NoActiveSlot);
    }
    if(state == E_GameFlowState::Loading){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_Busy);
    }
    // 3.5: re-enters the same sequence with the already-active slot. The file is read once no write is running and the cover has had a moment to draw.
    beginLoad(true);
    whenSaveIsIdle([this](){
        runAfterCoverLead([this](){
            readSlotThenTravel(true);   // the level is the game level: a failure goes back to the menu
        });
    });
    return FS_GameFlowResult::ok();
}

FS_GameFlowResult UGameFlowSubsystem::deleteSlot(const FString& slotName){
    if(!isHostOrOffline()){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_NotAuthority);
    }
    if(state != E_GameFlowState::MainMenu){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_Busy);
    }
    // 3.1: Doc B17 shows the confirmation that names the slot BEFORE it calls this. Nothing is ever deleted automatically (R13 3.11).
    const FS_SaveResult deleted = getSave()->deleteSlot(slotName);
    if(!deleted.success){
        return FS_GameFlowResult::fail(deleted.failReasonTag);
    }
    if(activeSlot.slotName == slotName){
        activeSlot = FS_ActiveSlotInfo();
    }
    if(selectedSlotName == slotName){
        selectedSlotName.Reset();
    }
    if(newGameSettingsSlot == slotName){
        newGameSettingsSlot.Reset();
    }
    return FS_GameFlowResult::ok();
}

void UGameFlowSubsystem::chooseNewCharacterForRefusedFile(){
    refusedFileUsesNewCharacter = true;
    UE_LOG(LogAwakenGameFlow, Log, TEXT("The host chose a new character for a refused Character file (next load only)."));
}

// ---- The cover (Doc B16, SIM-LOAD-001/002) ---------------------------------------------------------------------------------
// B06 shows B16's cover for its own loads, opens the gates it owns (SaveRestored, PawnReady, CharacterRestored) and completes the load on
// Loading.Finished. With no loading screen (a dedicated server, or a reason with no cover) B06 completes at once, as before.

ULoadingScreenSubsystem* UGameFlowSubsystem::getLoading() const{
    UGameInstance* gameInstance = GetGameInstance();
    return gameInstance != nullptr ? gameInstance->GetSubsystem<ULoadingScreenSubsystem>() : nullptr;
}

void UGameFlowSubsystem::showCover(const TCHAR* reasonTag){
    coverReason = FGameplayTag::RequestGameplayTag(FName(reasonTag), false);
    coverFinished = false;
    coverShown = false;
    if(ULoadingScreenSubsystem* loading = getLoading()){
        loading->showLoading(coverReason);
        coverShown = loading->isLoading();
    }
    UE_LOG(LogAwakenGameFlow, Log, TEXT("Cover up (%s)%s."), reasonTag, coverShown ? TEXT("") : TEXT(": no cover for this reason, the load completes on its own"));
}

void UGameFlowSubsystem::openCoverGate(const TCHAR* gateTag){
    UE_LOG(LogAwakenGameFlow, Log, TEXT("Gate open: %s"), gateTag);
    addTrace(FString::Printf(TEXT("Gate:%s"), gateTag));
    if(coverShown){
        if(ULoadingScreenSubsystem* loading = getLoading()){
            loading->openGate(FGameplayTag::RequestGameplayTag(FName(gateTag), false));
        }
    }
}

void UGameFlowSubsystem::failCover(const FGameplayTag& reason){
    UE_LOG(LogAwakenGameFlow, Log, TEXT("Cover error: %s"), *reason.ToString());
    ULoadingScreenSubsystem* loading = coverShown ? getLoading() : nullptr;
    // B16's own failure (a gate timeout) reaches failLoad through onLoadingFailed: the dialogue is already up, so it is not raised twice.
    if(loading != nullptr && loading->isLoading() && loading->getState().phase != E_LoadingPhase::Failed){
        loading->failLoading(coverReason, reason);
    }
}

void UGameFlowSubsystem::registerLoadingListeners(){
    UGameplayMessageSubsystem* messages = getMessages();
    if(messages == nullptr){
        return;
    }
    // Game instance scope on both sides: the router and this subsystem live as long as each other, so the object form is not needed.
    const TWeakObjectPtr<UGameFlowSubsystem> weakThis(this);
    loadingFinishedHandle = messages->RegisterListener<FS_LoadingMessage>(T_Loading_Finished, [weakThis](FGameplayTag, const FS_LoadingMessage&){
        if(UGameFlowSubsystem* self = weakThis.Get()){ self->onLoadingFinished(); }
    });
    loadingFailedHandle = messages->RegisterListener<FS_LoadingMessage>(T_Loading_Failed, [weakThis](FGameplayTag, const FS_LoadingMessage& message){
        if(UGameFlowSubsystem* self = weakThis.Get()){ self->onLoadingFailed(message.reason, message.failCode); }
    });
    loadingRetryHandle = messages->RegisterListener<FS_LoadingMessage>(T_Loading_RetryRequested, [weakThis](FGameplayTag, const FS_LoadingMessage& message){
        if(UGameFlowSubsystem* self = weakThis.Get()){ self->onLoadingRetryRequested(message.reason); }
    });
    loadingReturnHandle = messages->RegisterListener<FS_LoadingMessage>(T_Loading_ReturnToMenuRequested, [weakThis](FGameplayTag, const FS_LoadingMessage& message){
        if(UGameFlowSubsystem* self = weakThis.Get()){ self->onLoadingReturnToMenuRequested(message.reason); }
    });
}

void UGameFlowSubsystem::unregisterLoadingListeners(){
    loadingFinishedHandle.Unregister();
    loadingFailedHandle.Unregister();
    loadingRetryHandle.Unregister();
    loadingReturnHandle.Unregister();
}

void UGameFlowSubsystem::onLoadingFinished(){
    coverFinished = true;
    if(state == E_GameFlowState::Loading && loadCompleteRaised && !loadAborted){
        onCoverGone();
    }
}

void UGameFlowSubsystem::onLoadingFailed(const FGameplayTag& reason, const FGameplayTag& failCode){
    // B16 failed B06's own cover (a gate that never opened: SIM-LOAD-001 (c), a load that used to wait forever). B06 fails the load the
    // normal way; B16's dialogue stays up and its two buttons come back here.
    if(!coverShown || reason != coverReason || state != E_GameFlowState::Loading || loadAborted || loadCompleteRaised){
        return;
    }
    failLoad(failCode.IsValid() ? failCode : T_GameFlow_FailReason_PlayerRestoreFailed.GetTag(), false);
}

void UGameFlowSubsystem::onLoadingRetryRequested(const FGameplayTag& reason){
    // A guest's join is repeated through Doc B20, which has no retry entry yet: Try Again for a join goes back to the menu.
    if(reason == T_Loading_Reason_JoinSession.GetTag() || retrySlotName.IsEmpty() || !isHostOrOffline()){
        UE_LOG(LogAwakenGameFlow, Log, TEXT("Try Again for %s: nothing to repeat here, returning to the Main Menu."), *reason.ToString());
        onLoadingReturnToMenuRequested(reason);
        return;
    }
    const FString slot = retrySlotName;
    retrySlotName.Reset();
    if(state != E_GameFlowState::MainMenu){
        setState(E_GameFlowState::MainMenu);   // failLoad left the flow ready for a new request; make sure of it
    }
    // Continue also covers a new game whose first load failed: a slot with no files continues as a new world (R13 3.8).
    const FS_GameFlowResult result = continueGame(slot);
    if(!result.success){
        UE_LOG(LogAwakenGameFlow, Warning, TEXT("Try Again for slot '%s' was refused (%s): returning to the Main Menu."), *slot, *result.failReasonTag.ToString());
        onLoadingReturnToMenuRequested(reason);
    }
}

void UGameFlowSubsystem::onLoadingReturnToMenuRequested(const FGameplayTag& reason){
    retrySlotName.Reset();
    if(!isHostOrOffline()){
        leaveAsGuest();   // Doc B20: a guest goes offline and opens the menu; B16's cover waits for the menu map
        return;
    }
    if(USaveSubsystem* save = getSave()){
        save->clearAllRestoreMarks();
        save->unloadSlot();
    }
    activeSlot = FS_ActiveSlotInfo();
    setState(E_GameFlowState::Loading);   // the menu GameMode calls notifyMainMenuReady
    openMainMenuLevel();
}

// ---- Transition (Doc B06 3.3 to 3.5) -----------------------------------------------------------------------------------

void UGameFlowSubsystem::beginLoad(bool isReload){
    loadIsReload = isReload;
    worldRestoreDone = false;
    localPlayerRestored = false;
    loadCompleteRaised = false;
    loadAborted = false;
    usedBackup = false;
    coverFinished = false;
    loadTrace.Reset();
    timings = FS_GameFlowTimings();
    loadStartSeconds = FPlatformTime::Seconds();
    levelOpenStartSeconds = 0.0;

    // 3.4 step 3: the Loading layer replaces whatever was on top, Menu or Gameplay alike (3.5). The widgets listen to onStateChanged.
    setState(E_GameFlowState::Loading);
    showCover(isReload ? TEXT("Loading.Reason.ReloadSave") : TEXT("Loading.Reason.MenuToWorld"));
    raiseLoadStarted();
    addTrace(TEXT("LoadStarted"));
}

// Decision D1: the cover is up, a moment has passed, and only now does the blocking read run.
void UGameFlowSubsystem::runAfterCoverLead(TFunction<void()> thenDo){
    FTSTicker::GetCoreTicker().RemoveTicker(deferredTicker);
    const float lead = UAwakenGameFlowSettings::get()->coverLeadSeconds;
    deferredTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, thenDo](float){
        deferredTicker.Reset();
        thenDo();
        return false;   // one shot
    }), lead);
}

void UGameFlowSubsystem::readSlotThenTravel(bool reopenMenuOnFailure){
    USaveSubsystem* save = getSave();

    // A slot that was never saved has no files. Continue and Reload then start the opening state, exactly as startNewGame does (R13 3.8, Index A93).
    const bool neverSaved = !save->slotHasFiles(activeSlot.slotName);

    const double readStartSeconds = FPlatformTime::Seconds();
    const FS_SaveResult loaded = save->loadSlot(activeSlot.slotName);   // atomic; for a never-saved slot it calls beginNewWorld itself
    timings.loadSlotMs = (FPlatformTime::Seconds() - readStartSeconds) * 1000.0;
    if(!loaded.success){
        // SlotUnreadable, ManifestInvalid and so on. The state returns to MainMenu and GameFlow.LoadFailed carries the reason; the slot screen
        // offers: try again, delete this slot, start a new game (Index A102, ST-08). Nothing was changed on disk.
        failLoad(loaded.failReasonTag, reopenMenuOnFailure);
        return;
    }
    usedBackup = save->didLastLoadUseBackup();   // decision D11: the cover shows the one-time notice (B16 3.6)
    activeSlot.isNewGame = neverSaved;
    addTrace(TEXT("SlotRead"));

    if(neverSaved){
        if(loadIsReload){
            // A death before the first save restarts at the opening state. The world keeps the difficulty it has.
            if(const UDifficultySubsystem* difficulty = getDifficulty()){
                newGameSettings.difficulty = difficulty->getDifficulty();
                newGameSettings.peacefulOptions = difficulty->getPeacefulOptions();
                newGameSettingsSlot = activeSlot.slotName;
            }
        }else if(newGameSettingsSlot != activeSlot.slotName){
            // The slot exists but the app was restarted before it was ever saved: the difficulty that was chosen is gone (decision D3).
            UE_LOG(LogAwakenGameFlow, Warning, TEXT("Slot '%s' was never saved and no new-game settings are known: Normal, all meters on."), *activeSlot.slotName);
            newGameSettings = FS_NewGameSettings();
            newGameSettingsSlot = activeSlot.slotName;
        }
    }
    beginLevelTransition();
}

FS_GameFlowResult UGameFlowSubsystem::beginLevelTransition(){
    const UAwakenGameFlowSettings* settings = UAwakenGameFlowSettings::get();
    UWorld* world = GetGameInstance() != nullptr ? GetGameInstance()->GetWorld() : nullptr;
    if(world == nullptr || settings->gameLevel.IsNull()){
        UE_LOG(LogAwakenGameFlow, Error, TEXT("gameLevel is not set: Project Settings > Awaken > Game Flow."));
        failLoad(T_GameFlow_FailReason_LevelNotConfigured, false);   // the level is still the menu
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_LevelNotConfigured);
    }

    // PlayerStates are recreated on a level change and Save's restore marks live longer than a level (SaveSubsystem.h): every level change clears them.
    getSave()->clearAllRestoreMarks();

    // New game (and Continue of a never-saved slot): the chosen difficulty is the FIRST setup step, before the level opens (3.4 step 6, S1-F13).
    // No GameState exists yet; the Difficulty carrier takes the value at GameState begin play. SaveRestored fires after this.
    if(activeSlot.isNewGame){
        if(UDifficultySubsystem* difficulty = getDifficulty()){
            difficulty->applyChosenDifficulty(newGameSettings.difficulty, newGameSettings.peacefulOptions);
        }
    }

    // 3.3: blocking plus cover. The cover hides the hitch. Upgrading to async touches only this function.
    // Doc B20 Step 11: a co-op host opens the level as a listen server, so guests can connect. Offline never listens.
    FString travelOptions;
    const USessionHandshakeSubsystem* handshake = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<USessionHandshakeSubsystem>() : nullptr;
    if(handshake != nullptr && handshake->getSessionMode() == E_SessionMode::P2PCoop && handshake->isCheckingPeers()){
        travelOptions = TEXT("listen");
    }
    levelOpenStartSeconds = FPlatformTime::Seconds();
    UGameplayStatics::OpenLevelBySoftObjectPtr(world, settings->gameLevel, true, travelOptions);
    return FS_GameFlowResult::ok();
}

void UGameFlowSubsystem::whenSaveIsIdle(TFunction<void()> thenDo){
    USaveSubsystem* save = getSave();
    if(save == nullptr || !save->hasPendingSaves()){
        thenDo();
        return;
    }
    // SaveSubsystem.h: the slot changes refuse with SaveInProgress while a write runs. Drop what is only waiting, let the running write finish, then go on.
    save->cancelPendingRequests();
    waitedForSaveSeconds = 0.0f;
    FTSTicker::GetCoreTicker().RemoveTicker(saveIdleTicker);
    saveIdleTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, thenDo](float deltaTime){
        USaveSubsystem* currentSave = getSave();
        if(currentSave == nullptr || !currentSave->hasPendingSaves()){
            saveIdleTicker.Reset();
            thenDo();
            return false;   // stop ticking
        }
        waitedForSaveSeconds += deltaTime;
        if(waitedForSaveSeconds >= UAwakenGameFlowSettings::get()->saveIdleWaitSeconds){
            saveIdleTicker.Reset();
            failLoad(T_Save_FailReason_SaveInProgress, true);
            return false;
        }
        return true;
    }));
}

FGameplayTag UGameFlowSubsystem::canReturnToMainMenu(bool leaveAnyway) const{
    if(!isHostOrOffline()){
        return T_GameFlow_FailReason_NotAuthority.GetTag();   // a guest leaves through Doc B20 (leaveAsGuest)
    }
    if(state != E_GameFlowState::InGame){
        return T_GameFlow_FailReason_Busy.GetTag();
    }
    // SIM-FLOW-001: with no menu level the request used to say "accepted" and stay in the live world while every listener believed it was
    // in the menu. Refuse instead.
    if(UAwakenGameFlowSettings::get()->mainMenuLevel.IsNull()){
        return T_GameFlow_FailReason_LevelNotConfigured.GetTag();
    }
    // Quitting loses the unsaved progress with no warning (3.9, Index A50). A save that is being written is the one thing worth waiting for.
    // Doc B20 Step 16: the host may confirm "Leave anyway", which waits for the running write but drops what is only queued.
    if(!leaveAnyway && getSave()->hasPendingSaves()){
        return T_Save_FailReason_SaveInProgress.GetTag();
    }
    return FGameplayTag();
}

FS_GameFlowResult UGameFlowSubsystem::returnToMainMenu(bool leaveAnyway){
    const FGameplayTag blocked = canReturnToMainMenu(leaveAnyway);
    if(blocked.IsValid()){
        return FS_GameFlowResult::fail(blocked);
    }
    USaveSubsystem* save = getSave();
    if(save->hasPendingSaves()){
        // leaveAnyway: drop the queue, wait for the running write, then go on without asking again.
        whenSaveIsIdle([this](){
            returnToMainMenu(false);
        });
        return FS_GameFlowResult::ok();
    }
    save->unloadSlot();
    save->clearAllRestoreMarks();
    activeSlot = FS_ActiveSlotInfo();
    setState(E_GameFlowState::Loading);
    // No cover (B16 3.7, conflict 1): the engine-level bridge hides the switch to the menu.
    openMainMenuLevel();
    return FS_GameFlowResult::ok();
}

// ---- The guest's side of a join (Doc B20 Step 12 and 16) ----------------------------------------------------------------

FS_GameFlowResult UGameFlowSubsystem::beginGuestJoin(){
    if(state != E_GameFlowState::MainMenu){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_Busy.GetTag());
    }
    setState(E_GameFlowState::Loading);   // the Loading layer is pushed by the widgets (D5); the cover itself is the session's call to B16
    addTrace(TEXT("GuestJoinBegin"));
    return FS_GameFlowResult::ok();
}

void UGameFlowSubsystem::completeGuestJoin(){
    if(state != E_GameFlowState::Loading){
        return;
    }
    addTrace(TEXT("GuestJoinComplete"));
    setState(E_GameFlowState::InGame);
    raiseReadyForGameplay();   // local on this machine, like on the host (Doc02 19.2)
    addTrace(TEXT("ReadyForGameplay"));
}

FS_GameFlowResult UGameFlowSubsystem::leaveAsGuest(){
    // Not isHostOrOffline(): by the time a lost connection reaches here the world may already be the engine's default map (not a client world any more).
    // Only a machine that is a server refuses.
    const UWorld* world = GetGameInstance() != nullptr ? GetGameInstance()->GetWorld() : nullptr;
    if(world != nullptr && (world->GetNetMode() == NM_ListenServer || world->GetNetMode() == NM_DedicatedServer)){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_NotAuthority.GetTag());
    }
    setState(E_GameFlowState::Loading);
    openMainMenuLevel();   // state stays Loading until the menu GameMode calls notifyMainMenuReady
    return FS_GameFlowResult::ok();
}

void UGameFlowSubsystem::openMainMenuLevel(){
    const UAwakenGameFlowSettings* settings = UAwakenGameFlowSettings::get();
    UWorld* world = GetGameInstance() != nullptr ? GetGameInstance()->GetWorld() : nullptr;
    if(world == nullptr || settings->mainMenuLevel.IsNull()){
        // Not configured yet (you may have no menu level in the first tests): stay where we are and say so.
        UE_LOG(LogAwakenGameFlow, Warning, TEXT("mainMenuLevel is not set (Project Settings > Awaken > Game Flow): the menu cannot be opened."));
        setState(E_GameFlowState::MainMenu);
        return;
    }
    // The state stays Loading until the menu GameMode calls notifyMainMenuReady (Step 13.3).
    UGameplayStatics::OpenLevelBySoftObjectPtr(world, settings->mainMenuLevel);
}

void UGameFlowSubsystem::notifyMainMenuReady(){
    UE_LOG(LogAwakenGameFlow, Log, TEXT("The Main Menu is ready."));
    setState(E_GameFlowState::MainMenu);
}

// ---- Completion and failure (decisions D4, D12) --------------------------------------------------------------------------

void UGameFlowSubsystem::tryCompleteLoad(){
    if(state != E_GameFlowState::Loading || loadAborted || loadCompleteRaised || !worldRestoreDone || !localPlayerRestored){
        return;
    }
    loadCompleteRaised = true;
    refusedFileUsesNewCharacter = false;   // the host's choice was for this load only (decision D7)
    timings.totalMs = (FPlatformTime::Seconds() - loadStartSeconds) * 1000.0;
    raiseLoadCompleted();   // 3.4 step 7: the cover may begin to lift. It carries usedBackup (D11)
    addTrace(TEXT("LoadCompleted"));

    // B16 lifts the cover when every gate for the reason is open; its Loading.Finished calls onCoverGone (onLoadingFinished). With no
    // cover, or when the cover is already gone, B06 completes at once.
    const ULoadingScreenSubsystem* loading = coverShown ? getLoading() : nullptr;
    if(loading == nullptr || !loading->isLoading() || coverFinished){
        onCoverGone();
    }
}

void UGameFlowSubsystem::onCoverGone(){
    if(state != E_GameFlowState::Loading || loadAborted || !loadCompleteRaised){
        return;   // the cover can only be gone after B06 finished, and never after a failure
    }
    addTrace(TEXT("CoverGone"));
    setState(E_GameFlowState::InGame);   // the Loading layer pops and the Gameplay layer is pushed (3.4 step 7)
    raiseReadyForGameplay();
    addTrace(TEXT("ReadyForGameplay"));
    UE_LOG(LogAwakenGameFlow, Log, TEXT("Load timings: read %.1f ms, level open %.1f ms, world restore %.1f ms, player restore %.1f ms, total %.1f ms."),
        timings.loadSlotMs, timings.levelOpenMs, timings.worldRestoreMs, timings.playerRestoreMs, timings.totalMs);
}

void UGameFlowSubsystem::failLoad(const FGameplayTag& reason, bool reopenMenu){
    UE_LOG(LogAwakenGameFlow, Error, TEXT("Load failed: %s. Nothing was written or deleted."), *reason.ToString());
    FTSTicker::GetCoreTicker().RemoveTicker(saveIdleTicker);
    FTSTicker::GetCoreTicker().RemoveTicker(deferredTicker);
    saveIdleTicker.Reset();
    deferredTicker.Reset();
    loadAborted = true;
    refusedFileUsesNewCharacter = false;
    addTrace(FString::Printf(TEXT("LoadFailed:%s"), *reason.ToString()));
    raiseLoadFailed(reason);   // before activeSlot is cleared: the payload carries the slot name
    retrySlotName = activeSlot.slotName;   // B16's Try Again repeats this slot
    failCover(reason);

    if(USaveSubsystem* save = getSave()){
        save->clearAllRestoreMarks();
        save->unloadSlot();   // SaveSubsystem.h: "B06's failLoad calls it". A running write is never interrupted: unloadSlot ignores the call then.
    }
    activeSlot = FS_ActiveSlotInfo();
    worldRestoreDone = false;
    localPlayerRestored = false;

    if(reopenMenu){
        openMainMenuLevel();   // state stays Loading until the menu says it is ready
    }else{
        setState(E_GameFlowState::MainMenu);
    }
}

// ---- World restore (Doc B06 3.6, 4.1) -----------------------------------------------------------------------------------

void UGameFlowSubsystem::applySaveDataToWorld(AAwakenGameMode* gameMode){
    USaveSubsystem* save = getSave();
    save->clearAllRestoreMarks();   // a level that has just opened has nothing marked restored
    worldRestoreDone = false;
    localPlayerRestored = false;
    loadAborted = false;
    if(levelOpenStartSeconds > 0.0){
        timings.levelOpenMs = (FPlatformTime::Seconds() - levelOpenStartSeconds) * 1000.0;   // OpenLevel to StartPlay
        levelOpenStartSeconds = 0.0;
    }

    // New game, and Continue of a never-saved slot: no restore (3.4 step 6). The level's default state stands and the new-world setup runs.
    const double restoreStartSeconds = FPlatformTime::Seconds();
    const bool succeeded = activeSlot.isNewGame ? runNewWorldSetup(gameMode) : runWorldRestoreSteps();
    timings.worldRestoreMs = (FPlatformTime::Seconds() - restoreStartSeconds) * 1000.0;
    if(!succeeded){
        failLoad(T_GameFlow_FailReason_WorldRestoreFailed, true);   // decision D4
        return;
    }

    // From here Save accepts a save from a restored player. The player's own mark comes in finishCharacterRestore (Step 12).
    save->markWorldRestored(true);

    // Step 13 of the table: hand over to the GameMode (Doc B19 4). It raises GameFlow.WorldRestored FIRST, then releases the held players;
    // the Player restore of every held player runs inside this call (Step 12).
    gameMode->onWorldRestoreFinished();

    if(loadAborted){
        return;   // a player's restore failed inside the call and failLoad already ran
    }
    openCoverGate(TEXT("Loading.Gate.SaveRestored"));   // end of the restore order, or of the new-world setup (S1-F07, S1-F13)
    worldRestoreDone = true;
    tryCompleteLoad();
}

bool UGameFlowSubsystem::runWorldRestoreSteps(){
    USaveSubsystem* save = getSave();
    for(const FS_GameFlowRestoreStep& step : FGameFlowRestoreOrder::world()){
        if(!step.isWorldBags && step.saveKey.IsNone()){
            UE_LOG(LogAwakenGameFlow, Log, TEXT("World restore step %s skipped (framework not built yet): %s"), *step.number, *step.label);
            addTrace(FString::Printf(TEXT("W%s skipped"), *step.number));
            continue;
        }
#if !UE_BUILD_SHIPPING
        if(devFailStep == step.number){
            UE_LOG(LogAwakenGameFlow, Warning, TEXT("DevFailStep: World restore step %s is made to fail."), *step.number);
            return false;
        }
#endif
        const FS_SaveResult result = step.isWorldBags ? save->restoreWorldBags() : save->restoreWorldParticipant(step.saveKey);
        if(!result.success){
            // Nothing is written or deleted (R13 3.11). The caller aborts the load.
            UE_LOG(LogAwakenGameFlow, Error, TEXT("World restore step %s FAILED (%s): %s"), *step.number, *result.failReasonTag.ToString(), *step.label);
            return false;
        }
        UE_LOG(LogAwakenGameFlow, Log, TEXT("World restore step %s done: %s"), *step.number, *step.label);
        addTrace(FString::Printf(TEXT("W%s"), *step.number));
    }

    // Doc R06 (guide 8.1 and 8.4, row 3). Save answers Ok without calling the participant when the file has no Progression record (a World file older than that
    // framework). Unseeded, the set refuses every unlock (NotReady) and is never written, so the world would stay broken in every later save too.
    // After the loop, so the restored difficulty decides the Peaceful grant. isReady() keeps a set that the file did restore untouched.
    UProgressionComponent* progression = UProgressionComponent::findProgression(GetGameInstance());
    if(progression == nullptr){
        UE_LOG(LogAwakenGameFlow, Error, TEXT("World restore: no Progression component (is the GameState a BP of AAwakenGameState?). Nothing can be unlocked in this world."));
        return true;
    }
    if(!progression->isReady()){
        if(!progression->seedNewWorld()){
            UE_LOG(LogAwakenGameFlow, Error, TEXT("World restore: the file has no Progression record and the unlocked set could not be seeded."));
            return false;
        }
        UE_LOG(LogAwakenGameFlow, Warning, TEXT("World restore: the file has no Progression record. The unlocked set was seeded as for a new world."));
        addTrace(TEXT("ProgressionSeeded"));
    }
    return true;
}

bool UGameFlowSubsystem::runNewWorldSetup(AAwakenGameMode* gameMode){
    // The difficulty was applied before the level opened (beginLevelTransition). Nothing to do for it here.
    UTimeSubsystem* time = UTimeSubsystem::get(gameMode);
    UWeatherSubsystem* weather = UWeatherSubsystem::get(gameMode);
    UProgressionComponent* progression = UProgressionComponent::findProgression(gameMode);
    if(time == nullptr || weather == nullptr || progression == nullptr){
        UE_LOG(LogAwakenGameFlow, Error, TEXT("New-world setup: Time, Weather or Progression is missing (is the GameState a BP of AAwakenGameState?)."));
        return false;
    }

    // The guards keep a second call harmless. The subsystems are world subsystems, so they are fresh in a freshly opened level.
    if(!time->isClockReady()){
        time->initializeNewWorld();
    }
    if(!weather->isWeatherReady()){
        weather->initializeNewWorld();
    }
    if(!progression->isReady()){
        if(!progression->seedNewWorld()){
            UE_LOG(LogAwakenGameFlow, Error, TEXT("New-world setup: Progression could not be seeded."));
            return false;
        }
    }
    UE_LOG(LogAwakenGameFlow, Log, TEXT("New-world setup done: Time, Weather, Progression."));
    addTrace(TEXT("NewWorldSetup"));
    return true;
}

// ---- Player restore (Doc B06 3.6, P1 to P6) -----------------------------------------------------------------------------

FS_GameFlowResult UGameFlowSubsystem::restorePlayer(AAwakenGameMode* gameMode, APlayerController* controller){
    USaveSubsystem* save = getSave();
    APlayerState* playerState = controller != nullptr ? controller->PlayerState : nullptr;
    if(gameMode == nullptr || save == nullptr || playerState == nullptr){
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_PlayerRestoreFailed);
    }
    const double startSeconds = FPlatformTime::Seconds();
    ON_SCOPE_EXIT{
        timings.playerRestoreMs += (FPlatformTime::Seconds() - startSeconds) * 1000.0;
    };
    const FString who = GetNameSafe(playerState);

    // P1: the identity is known (platform account id, with a local unique id as fallback; offline play uses the cached platform id, then the local id).
    if(!playerState->Implements<UBPI_SavePlayerSubject>() || IBPI_SavePlayerSubject::Execute_getPlayerIdentity(playerState).IsEmpty()){
        return FS_GameFlowResult::fail(T_Save_FailReason_NoIdentity);
    }
    addTrace(FString::Printf(TEXT("P1 %s"), *who));

    // P2: choose the source. Read only: it changes nothing, so it may run twice.
    // The hold of an away player can run out between Preview and Begin (Save then answers RestoreFailed): Save's rule is to preview again.
    FS_CharacterRestorePlan plan;
    FS_SaveResult begun;
    for(int32 attempt = 0; attempt < 2; attempt++){
        plan = save->previewCharacterRestore(playerState);
        // A file written by a newer game is never restored or replaced (Save refuses it at Begin as well).
        if(plan.source == E_SaveRestoreSource::FileUnsupported){
            return FS_GameFlowResult::fail(T_Save_FailReason_SchemaTooNew);
        }
        // Decision D7: a file that failed its check. Without the host's choice the player is refused and nothing is overwritten.
        // With the choice, Begin proceeds as a NEW character (Save: a FileRefused plan has no source) and the refused file stays set aside.
        if(plan.source == E_SaveRestoreSource::FileRefused && !refusedFileUsesNewCharacter){
            return FS_GameFlowResult::fail(T_Save_FailReason_CorruptFile);   // TODO_B17: the host's choice dialogue calls chooseNewCharacterForRefusedFile
        }
        addTrace(FString::Printf(TEXT("P2 %s"), *UEnum::GetValueAsString(plan.source)));
        // P4, database half (decision D2). Pins the source; from here a restore never looks it up again.
        begun = save->beginCharacterRestore(playerState, plan);
        if(begun.success || begun.failReasonTag != T_Save_FailReason_RestoreFailed){
            break;
        }
    }
    if(!begun.success){
        save->finishCharacterRestore(playerState, plan, false);   // the player stays NOT restored; their file is left untouched
        return FS_GameFlowResult::fail(begun.failReasonTag);
    }
    addTrace(FString::Printf(TEXT("P4 %s"), *who));

    const FS_GameFlowResult result = runPlayerRestore(gameMode, controller, plan);
    // false = the player stays NOT restored: the save gate refuses them and their previous file is carried untouched (Save: "never saved over").
    save->finishCharacterRestore(playerState, plan, result.success);
    if(!result.success){
        return result;
    }

    // P6, B06's part: the per-player state is restored and the player is marked. The cover lifts when every gate for the reason is open.
    addTrace(FString::Printf(TEXT("P6 %s"), *who));
    if(controller->IsLocalController()){
        openCoverGate(TEXT("Loading.Gate.CharacterRestored"));
        localPlayerRestored = true;
        tryCompleteLoad();
    }
    return FS_GameFlowResult::ok();
}

FS_GameFlowResult UGameFlowSubsystem::runPlayerRestore(AAwakenGameMode* gameMode, APlayerController* controller, const FS_CharacterRestorePlan& plan){
    USaveSubsystem* save = getSave();
    APlayerState* playerState = controller->PlayerState;

    // The saved position is a Character snapshot, so it is read through the participant. It only REMEMBERS the position: no pawn exists yet.
    FVector savedLocation = FVector::ZeroVector;
    float savedYaw = 0.0f;
    bool hasSaved = false;
    UGameFlowPositionSaveParticipant* positionSave = playerState->FindComponentByClass<UGameFlowPositionSaveParticipant>();
    if(positionSave != nullptr){
        positionSave->clearRestoredPosition();
        const FS_SaveResult positionResult = save->restorePlayerParticipant(playerState, positionSave->saveKey);
        if(!positionResult.success){
            return FS_GameFlowResult::fail(positionResult.failReasonTag);
        }
        hasSaved = positionSave->getRestoredPosition(savedLocation, savedYaw);   // false for a new character: no record
    }

#if !UE_BUILD_SHIPPING
    if(hasSaved && cvarDevBlockSavedSpot.GetValueOnGameThread() != 0){
        spawnDevBlocker(gameMode->GetWorld(), savedLocation);   // the situation most likely to break: the saved spot is blocked
    }
#endif

    // P3: the game-start location is Doc B02's Game-Start checkpoint, else the map's PlayerStart (B02 guide CP3.2).
    const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(gameMode);
    const AActor* fallbackStart = checkpoints == nullptr ? gameMode->FindPlayerStart(controller) : nullptr;
    const FTransform gameStartTransform = checkpoints != nullptr ? checkpoints->getGameStartTransform(controller)
        : (fallbackStart != nullptr ? fallbackStart->GetActorTransform() : FTransform::Identity);
    const FVector gameStartLocation = gameStartTransform.GetLocation();
    const float gameStartYaw = gameStartTransform.Rotator().Yaw;

    // The saved position is checked first. Unusable (a piece overlaps it, or no ground): the nearest Save Point, then the game start. Pawns never count (D9).
    const FS_GameFlowSpotResult spot = FGameFlowSafeSpot::resolve(gameMode->GetWorld(), hasSaved, savedLocation, gameStartLocation);
    if(!spot.found){
        UE_LOG(LogAwakenGameFlow, Error, TEXT("No usable spot for %s, not even at the game start. Spawning at the game start anyway."), *GetNameSafe(playerState));
    }
    UE_LOG(LogAwakenGameFlow, Log, TEXT("P3 %s: spawn at rung %s"), *GetNameSafe(playerState), *UEnum::GetValueAsString(spot.rung));
    addTrace(FString::Printf(TEXT("P3 %s"), *UEnum::GetValueAsString(spot.rung)));

    // TODO_D1: add the spawn spot as a streaming source here, before the cover lifts (B16 3.3, World Partition decision D1). Until D1 is decided the
    // persistent level is not partitioned and there is nothing to add.
    // K5: a player with no saved character (no file, or a refused file the host chose to replace) is a NEW character. Checkpoint resets
    // the life state before the pawn spawns (CheckpointSubsystem.h: "next to R01's startNewCharacter, before the new pawn spawns").
    const bool isNewCharacter = plan.source == E_SaveRestoreSource::None || plan.source == E_SaveRestoreSource::FileRefused;
    if(isNewCharacter){
        if(UCheckpointSubsystem* checkpointsForReset = UCheckpointSubsystem::get(gameMode)){
            checkpointsForReset->resetForNewCharacter(playerState);
        }
    }
    const FRotator spawnRotation(0.0f, hasSaved ? savedYaw : gameStartYaw, 0.0f);
    gameMode->RestartPlayerAtTransform(controller, FTransform(spawnRotation, spot.location));
    if(controller->GetPawn() == nullptr){
        UE_LOG(LogAwakenGameFlow, Error, TEXT("RestartPlayerAtTransform produced no pawn for %s (is DefaultPawnClass set?)."), *GetNameSafe(playerState));
        return FS_GameFlowResult::fail(T_GameFlow_FailReason_PlayerRestoreFailed);
    }
    if(controller->IsLocalController()){
        openCoverGate(TEXT("Loading.Gate.PawnReady"));   // exists, is possessed, and the bag reconciliation (P4) is done
    }

    // P5: the player table, in order. The Inventory row is skipped when the world bag won: the player is Bagless and gets no bag contents.
    for(const FS_GameFlowRestoreStep& step : FGameFlowRestoreOrder::player()){
        if(step.saveKey.IsNone()){
            UE_LOG(LogAwakenGameFlow, Log, TEXT("Player restore step %s skipped (framework not built yet): %s"), *step.number, *step.label);
            addTrace(FString::Printf(TEXT("%s skipped"), *step.number));
            continue;
        }
        if(step.skipWhenBagless && plan.bagOutcome == E_SaveBagOutcome::WorldBagWinsPlayerBagless){
            UE_LOG(LogAwakenGameFlow, Log, TEXT("Player restore step %s skipped: the world bag won, the player is Bagless."), *step.number);
            addTrace(FString::Printf(TEXT("%s skipped"), *step.number));
            continue;
        }
#if !UE_BUILD_SHIPPING
        if(devFailStep == step.number){
            UE_LOG(LogAwakenGameFlow, Warning, TEXT("DevFailStep: Player restore step %s is made to fail."), *step.number);
            return FS_GameFlowResult::fail(T_GameFlow_FailReason_PlayerRestoreFailed);
        }
#endif
        const FS_SaveResult result = save->restorePlayerParticipant(playerState, step.saveKey);
        if(!result.success){
            UE_LOG(LogAwakenGameFlow, Error, TEXT("Player restore step %s FAILED (%s) for %s: %s"), *step.number, *result.failReasonTag.ToString(), *GetNameSafe(playerState), *step.label);
            return FS_GameFlowResult::fail(result.failReasonTag);
        }
        UE_LOG(LogAwakenGameFlow, Log, TEXT("Player restore step %s done: %s"), *step.number, *step.label);
        addTrace(FString::Printf(TEXT("%s"), *step.number));
    }
    // K5: a new character starts with its bag and the starting kit (R01 S9.8), then the equipment reset (R05 guide E7.4). Only on the
    // new-character path: a restored character keeps what P5c and P5d gave it, so a load never wipes a bag.
    if(isNewCharacter){
        UBFL_InventoryBag::startNewCharacter(playerState, plan.characterId.IsValid() ? plan.characterId : FGuid::NewGuid());
        if(UEquipmentComponent* equipment = UEquipmentComponent::findFor(playerState)){
            equipment->resetForNewCharacter();
        }
        UE_LOG(LogAwakenGameFlow, Log, TEXT("%s starts as a new character: bag and starting kit granted."), *GetNameSafe(playerState));
    }
    return FS_GameFlowResult::ok();
}

void UGameFlowSubsystem::onGameLevelReady(AAwakenGameMode* gameMode){
    if(gameMode == nullptr || !isHostOrOffline()){
        return;
    }
    if(state == E_GameFlowState::Loading){
        applySaveDataToWorld(gameMode);
        return;
    }

#if !UE_BUILD_SHIPPING
    if(cvarDevNewWorldWithoutSlot.GetValueOnGameThread() != 0){
        UE_LOG(LogAwakenGameFlow, Warning, TEXT("The game level opened with no load in progress: a new world with no slot (Awaken.GameFlow.DevNewWorldWithoutSlot). Saving is refused."));
        activeSlot = FS_ActiveSlotInfo();
        activeSlot.isNewGame = true;   // the difficulty stays whatever the Difficulty subsystem holds (Awaken.Difficulty.Set still works)
        beginLoad(false);   // state Loading, LoadStarted, a fresh trace. No level open is timed: there was none
        if(coverShown){
            if(ULoadingScreenSubsystem* loading = getLoading()){
                loading->openGate(T_Loading_Gate_MapLoaded.GetTag());   // the map is already loaded: no map load follows this cover
            }
        }
        applySaveDataToWorld(gameMode);
        return;
    }
#endif

    // Doc B20: a co-op start and a host handover both go through startNewGame or continueGame, so a level that opens with no load stays an error.
    UE_LOG(LogAwakenGameFlow, Error, TEXT("The game level opened with no load in progress. Returning to the Main Menu."));
    setState(E_GameFlowState::Loading);
    openMainMenuLevel();
}
