#include "LoadingScreenFramework/LoadingScreenSubsystem.h"
#include "ShaderPipelineCache.h"
#include "PipelineStateCache.h"
#include "LoadingScreenFramework/AwakenPreloadSubsystem.h"
#include "LoadingScreenFramework/AwakenLoadingSettings.h"
#include "LoadingScreenFramework/LoadingCoverWidget.h"
#include "LoadingScreenFramework/LoadingFailureWidget.h"
#include "LoadingScreenFramework/02Tags/T_LoadingScreenFramework.h"
#include "LoadingScreenFramework/03Interfaces/BPI_LoadingLayerHost.h"
#include "LocalizationFramework/LocalizationService.h"
#include "Blueprint/UserWidget.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "UObject/UObjectIterator.h"
// Part 2 (step 8): ground check, sleep skip read
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "WorldPartition/WorldPartitionSubsystem.h"
// TEMPORARY: EWorldPartitionRuntimeCellState must be fully defined here. The header below is a guess for 5.8 and is guarded so a wrong guess is not a new error.
// Find the real one (see Compile_Fix_Report.md, item 9), include it directly, and delete this guard.
#if __has_include("WorldPartition/WorldPartitionRuntimeCell.h")
#include "WorldPartition/WorldPartitionRuntimeCell.h"
#endif
#include "TimeFramework/TimeSubsystem.h"

DEFINE_LOG_CATEGORY(LogAwakenLoading);

void ULoadingScreenSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    collection.InitializeDependency<ULocalizationService>();   // the game name and the failure text: it exists before this one
    collection.InitializeDependency<UGameplayMessageSubsystem>();   // the four events are messages (Doc02 11)
    postLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &ULoadingScreenSubsystem::onPostLoadMap);
    if(GEngine != nullptr){
        travelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &ULoadingScreenSubsystem::onTravelFailure);   // *Verify* against 5.8
    }
}

void ULoadingScreenSubsystem::Deinitialize(){
    stopTicker();
    FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(postLoadMapHandle);
    if(GEngine != nullptr){
        GEngine->OnTravelFailure().Remove(travelFailureHandle);
    }
    Super::Deinitialize();
}

bool ULoadingScreenSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    return !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(outer);   // a dedicated server has no screen
}

// ---- Queries ----
bool ULoadingScreenSubsystem::isLoading() const{
    return loadingState.phase != E_LoadingPhase::Hidden;
}

bool ULoadingScreenSubsystem::isGateOpen(FGameplayTag gateTag) const{
    return loadingState.openGates.HasTagExact(gateTag);
}

FS_LoadingState ULoadingScreenSubsystem::getState() const{
    return loadingState;
}

FS_LoadingPresentation ULoadingScreenSubsystem::getPresentation() const{
    return currentPresentation;
}

bool ULoadingScreenSubsystem::allRequiredOpen() const{
    for(const FGameplayTag& gate : loadingState.requiredGates){
        if(!loadingState.openGates.HasTagExact(gate)){
            return false;
        }
    }
    return true;
}

// ---- showLoading ----
void ULoadingScreenSubsystem::showLoading(FGameplayTag reasonTag){
    const UAwakenLoadingSettings* settings = UAwakenLoadingSettings::get();
    const FS_LoadingReasonRule* rule = settings->findRule(reasonTag);
    if(rule == nullptr){
        UE_LOG(LogAwakenLoading, Warning, TEXT("showLoading: unknown reason %s, no cover"), *reasonTag.ToString());
        return;
    }
    if(!rule->showsCover){
        UE_LOG(LogAwakenLoading, Log, TEXT("showLoading: %s has no cover"), *reasonTag.ToString());
        return;
    }
    // FIX-7: everything the data names loads behind this cover (once per session); the ShadersReady gate waits for it.
    if(UAwakenPreloadSubsystem* preload = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<UAwakenPreloadSubsystem>() : nullptr){
        preload->beginPreload();
    }

    if(isLoading()){
        // B16 3.2: keep the current cover and update the reason. Open gates stay open.
        const bool wasLifting = loadingState.phase == E_LoadingPhase::Lifting;
        removeFailureWidget();   // a showLoading call while the dialogue is up (for example from a console command) closes it
        loadingState.reason = reasonTag;
        loadingState.requiredGates = rule->requiredGates;
        loadingState.timeoutSeconds = rule->timeoutSeconds;
        loadingState.startTime = FPlatformTime::Seconds();   // the new reason gets its own timeout
        loadingState.phase = E_LoadingPhase::Showing;
        if(rule->mapAlreadyLoaded){
            loadingState.openGates.AddTag(T_Loading_Gate_MapLoaded);   // no map load will follow for this reason
        }
        if(wasLifting){
            createCover();   // a lift in progress is cancelled: the widget was already fading, so it is built again at full strength
        }
        UE_LOG(LogAwakenLoading, Log, TEXT("showLoading: cover already up, reason is now %s"), *reasonTag.ToString());
        startTicker();
        evaluate();
        return;
    }

    loadingState = FS_LoadingState();
    loadingState.phase = E_LoadingPhase::Showing;
    loadingState.reason = reasonTag;
    loadingState.requiredGates = rule->requiredGates;
    loadingState.timeoutSeconds = rule->timeoutSeconds;
    loadingState.startTime = FPlatformTime::Seconds();
    if(rule->mapAlreadyLoaded){
        loadingState.openGates.AddTag(T_Loading_Gate_MapLoaded);
    }
    groundStableCount = 0;
    coverClassMissing = false;
    chooseScreen(reasonTag);
    createCover();
    startTicker();
    UE_LOG(LogAwakenLoading, Log, TEXT("showLoading: %s, screen %s, %d gates required"), *reasonTag.ToString(), *loadingState.screenId.ToString(), loadingState.requiredGates.Num());
}

// ---- Screen choice (B16 3.4) ----
// One fixed screen per reason, never random. The row whose reasonTags list the reason wins; a row with no tags is the fallback.
// The function changes nothing in the subsystem, so the bridge can ask for a presentation without a cover being up.
FS_LoadingPresentation ULoadingScreenSubsystem::buildPresentation(FGameplayTag reasonTag, FName& outScreenId, float& outMinimumShowSeconds) const{
    FS_LoadingPresentation presentation;
    outScreenId = NAME_None;
    outMinimumShowSeconds = 0.0f;
    const UAwakenLoadingSettings* settings = UAwakenLoadingSettings::get();
    const ULocalizationService* localization = GetGameInstance()->GetSubsystem<ULocalizationService>();
    presentation.title = localization != nullptr ? localization->getText(settings->gameNameKey) : FText::FromString(TEXT("The Awaken"));

    UDataTable* table = settings->screenTable.LoadSynchronous();
    const FS_LoadingScreenRow* chosen = nullptr;
    FName chosenId = NAME_None;
    if(table != nullptr){
        TArray<FName> rowNames = table->GetRowNames();
        rowNames.Sort([](const FName& left, const FName& right){ return left.LexicalLess(right); });   // the same row wins every time
        for(const FName& rowName : rowNames){
            const FS_LoadingScreenRow* candidate = table->FindRow<FS_LoadingScreenRow>(rowName, TEXT("ULoadingScreenSubsystem::buildPresentation"));
            if(candidate == nullptr){
                continue;
            }
            if(candidate->reasonTags.HasTagExact(reasonTag)){
                chosen = candidate;
                chosenId = rowName;
                break;   // a row that names the reason always beats the fallback
            }
            if(chosen == nullptr && candidate->reasonTags.IsEmpty()){
                chosen = candidate;
                chosenId = rowName;
            }
        }
    }

    // Missing art never fails a load: a plain cover with the game name is shown instead.
    if(chosen == nullptr){
        UE_LOG(LogAwakenLoading, Warning, TEXT("No loading screen row for %s. Showing the plain cover."), *reasonTag.ToString());
        return presentation;
    }
    outScreenId = chosenId;
    outMinimumShowSeconds = chosen->minimumShowSeconds;
    // Loaded now, before the map switch, so the engine-level bridge widget can draw it (step 9).
    presentation.background = chosen->backgroundImage.LoadSynchronous();
    return presentation;
}

void ULoadingScreenSubsystem::chooseScreen(FGameplayTag reasonTag){
    currentPresentation = buildPresentation(reasonTag, loadingState.screenId, loadingState.minimumShowSeconds);
}

FS_LoadingPresentation ULoadingScreenSubsystem::getBridgePresentation() const{
    if(isLoading()){
        return currentPresentation;
    }
    FName screenId;
    float minimumShowSeconds = 0.0f;
    return buildPresentation(T_Loading_Reason_MenuToWorld, screenId, minimumShowSeconds);   // no cover is up: the main screen
}

// ---- The cover widget ----
UObject* ULoadingScreenSubsystem::findLayerHost() const{
    const UGameInstance* gameInstance = GetGameInstance();
    if(gameInstance == nullptr){
        return nullptr;
    }
    if(UObject* cached = cachedLayerHost.Get()){
        return cached;
    }
    // UE 5.8: ULocalPlayer has no GetSubsystemArray. Walk the local player subsystems and keep the one of this game instance that implements the interface.
    for(TObjectIterator<ULocalPlayerSubsystem> it; it; ++it){
        ULocalPlayerSubsystem* subsystem = *it;
        const ULocalPlayer* localPlayer = subsystem != nullptr ? subsystem->GetLocalPlayer() : nullptr;
        if(localPlayer == nullptr || localPlayer->GetGameInstance() != gameInstance){
            continue;
        }
        if(subsystem->GetClass()->ImplementsInterface(UBPI_LoadingLayerHost::StaticClass())){
            cachedLayerHost = subsystem;
            return subsystem;
        }
    }
    return nullptr;
}

void ULoadingScreenSubsystem::createCover(){
    const UAwakenLoadingSettings* settings = UAwakenLoadingSettings::get();
    TSubclassOf<ULoadingCoverWidget> coverClass = settings->coverWidgetClass.LoadSynchronous();
    if(coverClass == nullptr){
        coverClassMissing = true;
        UE_LOG(LogAwakenLoading, Error, TEXT("coverWidgetClass is not set in Project Settings, Awaken, Loading Screen. The gates still run but nothing is drawn."));
        return;
    }
    removeCover();

    UObject* host = findLayerHost();
    if(host != nullptr){
        cover = IBPI_LoadingLayerHost::Execute_pushLoadingCover(host, coverClass);
    }else{
        // Interim path until B17 exists: a plain top-most viewport layer. The game instance is the owner, never the subsystem (B16 3.7).
        cover = CreateWidget<ULoadingCoverWidget>(GetGameInstance(), coverClass);
        if(cover != nullptr){
            cover->AddToViewport(settings->interimViewportZOrder);
            cover->ActivateWidget();
        }
    }
    if(cover != nullptr){
        cover->showScreen(currentPresentation);
        if(!pendingNotice.IsEmpty()){
            cover->showNotice(pendingNotice);
        }
    }
}

void ULoadingScreenSubsystem::removeCover(){
    if(cover == nullptr){
        return;
    }
    UObject* host = findLayerHost();
    if(host != nullptr){
        IBPI_LoadingLayerHost::Execute_popLoadingCover(host, cover);
    }else if(IsValid(cover)){
        cover->DeactivateWidget();
        cover->RemoveFromParent();
    }
    cover = nullptr;
}

// ---- Gates and lifting ----
void ULoadingScreenSubsystem::openGate(FGameplayTag gateTag){
    if(loadingState.phase != E_LoadingPhase::Showing && loadingState.phase != E_LoadingPhase::Lifting){
        UE_LOG(LogAwakenLoading, Verbose, TEXT("openGate %s ignored: no cover is up"), *gateTag.ToString());
        return;
    }
    if(loadingState.openGates.HasTagExact(gateTag)){
        return;
    }
    loadingState.openGates.AddTag(gateTag);
    UE_LOG(LogAwakenLoading, Log, TEXT("Gate open: %s after %.2f s"), *gateTag.ToString(), FPlatformTime::Seconds() - loadingState.startTime);
    evaluate();
}

void ULoadingScreenSubsystem::evaluate(){
    if(loadingState.phase != E_LoadingPhase::Showing || !allRequiredOpen()){
        return;
    }
    const double elapsed = FPlatformTime::Seconds() - loadingState.startTime;
    if(elapsed < loadingState.minimumShowSeconds){
        return;   // the screen does not flash: the ticker evaluates again
    }
    beginLift();
}

void ULoadingScreenSubsystem::beginLift(){
    const float fadeSeconds = UAwakenLoadingSettings::get()->fadeSeconds;
    loadingState.phase = E_LoadingPhase::Lifting;
    liftEndTime = FPlatformTime::Seconds() + fadeSeconds;
    if(IsValid(cover)){
        cover->beginLift(fadeSeconds);
    }
    UE_LOG(LogAwakenLoading, Log, TEXT("Lifting after %.2f s"), FPlatformTime::Seconds() - loadingState.startTime);
}

void ULoadingScreenSubsystem::finishLoading(){
    removeCover();
    const FGameplayTag reason = loadingState.reason;
    loadingState = FS_LoadingState();
    currentPresentation = FS_LoadingPresentation();
    pendingNotice = FText();
    UE_LOG(LogAwakenLoading, Log, TEXT("Finished: %s"), *reason.ToString());
    sendMessage(T_Loading_Finished, reason);   // Loading.Finished, after the cover is fully gone (B16 3.2)
}

// ---- The short-lived ticker (Doc02 section 5) ----
void ULoadingScreenSubsystem::startTicker(){
    stopTicker();
    tickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &ULoadingScreenSubsystem::onLoadingTick), UAwakenLoadingSettings::get()->tickIntervalSeconds);
}

void ULoadingScreenSubsystem::stopTicker(){
    if(tickerHandle.IsValid()){
        FTSTicker::GetCoreTicker().RemoveTicker(tickerHandle);
        tickerHandle.Reset();
    }
}

bool ULoadingScreenSubsystem::onLoadingTick(float deltaSeconds){
    const double now = FPlatformTime::Seconds();
    if(loadingState.phase == E_LoadingPhase::Lifting){
        if(now >= liftEndTime){
            finishLoading();
            return false;
        }
        return true;
    }
    if(loadingState.phase != E_LoadingPhase::Showing){
        return false;
    }

    if(!IsValid(cover) && !coverClassMissing && isGateOpen(T_Loading_Gate_MapLoaded)){
        createCover();   // the layer host may have appeared after the map loaded
    }
    checkGroundReady();
    checkSleepSkipDone();
    checkShadersReady();

    const double elapsed = now - loadingState.startTime;
    if(loadingState.timeoutSeconds > 0.0f && elapsed > loadingState.timeoutSeconds){
        FString missing;
        for(const FGameplayTag& gate : loadingState.requiredGates){
            if(!loadingState.openGates.HasTagExact(gate)){
                missing += gate.ToString() + TEXT(" ");
            }
        }
        UE_LOG(LogAwakenLoading, Warning, TEXT("Gate timeout after %.1f s. Still closed: %s"), elapsed, *missing);
        failLoading(loadingState.reason, T_Loading_FailReason_GateTimeout);
        return false;
    }
    evaluate();
    return true;
}

namespace{

    /** World Partition ground check (B16 3.3): every cell within the radius is loaded. A map that is not partitioned, such as the menu, has nothing to wait for. */
    bool isStreamingReadyAround(UWorld* world, const FVector& location, float radiusCm){
        if(!world->IsPartitionedWorld()){
            return true;
        }
        UWorldPartitionSubsystem* partition = UWorld::GetSubsystem<UWorldPartitionSubsystem>(world);
        if(partition == nullptr){
            return true;
        }
        FWorldPartitionStreamingQuerySource source;   // *Verify* this struct and IsStreamingCompleted against 5.8
        source.bSpatialQuery = true;
        source.Location = location;
        source.Radius = radiusCm;
        source.bUseGridLoadingRange = false;
        return partition->IsStreamingCompleted(EWorldPartitionRuntimeCellState::Activated, {source}, true);
    }

    /** The ground below the pawn has collision on this machine. Use the channel your terrain blocks; WorldStatic is the starting guess. */
    bool hasGroundBelow(UWorld* world, const APawn* pawn, const UAwakenLoadingSettings* settings){
        const FVector location = pawn->GetActorLocation();
        const FVector start = location + FVector(0.0, 0.0, settings->groundTraceUpCm);
        const FVector end = location - FVector(0.0, 0.0, settings->groundTraceDownCm);
        FCollisionQueryParams params(SCENE_QUERY_STAT(LoadingGroundCheck), false, pawn);
        FHitResult hit;
        return world->LineTraceSingleByChannel(hit, start, end, ECC_WorldStatic, params);
    }

}

void ULoadingScreenSubsystem::checkGroundReady(){
    if(!loadingState.requiredGates.HasTagExact(T_Loading_Gate_GroundReady) || loadingState.openGates.HasTagExact(T_Loading_Gate_GroundReady)){
        return;
    }
    if(!loadingState.openGates.HasTagExact(T_Loading_Gate_PawnReady)){
        groundStableCount = 0;   // no pawn yet: the saved position becomes a streaming source when it spawns (B06 step P3)
        return;
    }
    UGameInstance* gameInstance = GetGameInstance();
    UWorld* world = gameInstance != nullptr ? gameInstance->GetWorld() : nullptr;
    APlayerController* controller = world != nullptr ? gameInstance->GetFirstLocalPlayerController(world) : nullptr;
    APawn* pawn = controller != nullptr ? controller->GetPawn() : nullptr;
    if(pawn == nullptr){
        groundStableCount = 0;
        return;
    }
    const UAwakenLoadingSettings* settings = UAwakenLoadingSettings::get();
    if(!isStreamingReadyAround(world, pawn->GetActorLocation(), settings->getEffectiveGroundRadius()) || !hasGroundBelow(world, pawn, settings)){
        groundStableCount = 0;
        return;
    }
    groundStableCount++;
    if(groundStableCount >= settings->groundStableChecks){
        openGate(T_Loading_Gate_GroundReady);
    }
}

/** FIX-6 (D10, OPT-LDS-001): the cover waits while the GPU pipeline states are built and the FIX-7 preload runs, so the first frames after the
 *  lift do not compile them. A soft gate: it opens after shadersReadyTimeoutSeconds whatever the counters say, and never fails the load.
 *  The counters are engine internals (PipelineStateCache::NumActivePrecacheRequests, FShaderPipelineCache::NumPrecompilesRemaining: VERIFY
 *  their meaning after an engine update). Each machine builds its own PSOs, so the host and every guest wait for their own. */
void ULoadingScreenSubsystem::checkShadersReady(){
    if(!loadingState.requiredGates.HasTagExact(T_Loading_Gate_ShadersReady) || loadingState.openGates.HasTagExact(T_Loading_Gate_ShadersReady)){
        return;
    }
    const UAwakenLoadingSettings* settings = UAwakenLoadingSettings::get();
    const double elapsed = FPlatformTime::Seconds() - loadingState.startTime;
    if(elapsed >= settings->shadersReadyTimeoutSeconds){
        UE_LOG(LogAwakenLoading, Log, TEXT("ShadersReady: time limit (%.1f s) reached, the cover may lift anyway"), settings->shadersReadyTimeoutSeconds);
        openGate(T_Loading_Gate_ShadersReady);
        return;
    }
    // Precaching starts with the map's components: before the map and the pawn exist there is nothing meaningful to wait for yet.
    if(!loadingState.openGates.HasTagExact(T_Loading_Gate_MapLoaded) || !loadingState.openGates.HasTagExact(T_Loading_Gate_PawnReady)){
        return;
    }
    const UAwakenPreloadSubsystem* preload = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<UAwakenPreloadSubsystem>() : nullptr;
    const bool preloadDone = preload == nullptr || preload->isPreloadComplete();
    const uint32 precaching = PipelineStateCache::NumActivePrecacheRequests();
    const uint32 bundled = FShaderPipelineCache::NumPrecompilesRemaining();
    if(preloadDone && precaching == 0 && bundled == 0){
        UE_LOG(LogAwakenLoading, Log, TEXT("ShadersReady after %.1f s"), elapsed);
        openGate(T_Loading_Gate_ShadersReady);
    }
}

/** The one place this framework reads another framework (B16 3.3 and the amendment of Doc R12 3.7). B16 2 says this framework never asks another one, so this read is a named exception: one query, kept in this one function, with the include in this .cpp only (open item 10). */
void ULoadingScreenSubsystem::checkSleepSkipDone(){
    if(!loadingState.requiredGates.HasTagExact(T_Loading_Gate_SleepSkipDone) || loadingState.openGates.HasTagExact(T_Loading_Gate_SleepSkipDone)){
        return;
    }
    // The skip state replicates with the world state. Before that arrives it reads as "no skip", so wait for WorldStateReceived first.
    if(!loadingState.openGates.HasTagExact(T_Loading_Gate_WorldStateReceived)){
        return;
    }
    UGameInstance* gameInstance = GetGameInstance();
    UWorld* world = gameInstance != nullptr ? gameInstance->GetWorld() : nullptr;
    const UTimeSubsystem* time = world != nullptr ? UWorld::GetSubsystem<UTimeSubsystem>(world) : nullptr;
    if(time != nullptr && !time->isGroupSleepSkipRunning()){
        openGate(T_Loading_Gate_SleepSkipDone);
    }
}

// ---- Events: local Gameplay Messages (Doc02 11 and 19.2) ----
void ULoadingScreenSubsystem::sendMessage(FGameplayTag channel, FGameplayTag reasonTag, FGameplayTag failCode){
    UGameInstance* gameInstance = GetGameInstance();
    UGameplayMessageSubsystem* messages = gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
    if(messages == nullptr){
        return;
    }
    FS_LoadingMessage payload;
    payload.reason = reasonTag;
    payload.failCode = failCode;
    messages->BroadcastMessage(channel, payload);   // *Verify* the call against the plugin in 5.8, as in SaveSubsystem.cpp
}

// ---- Failure (B16 3.6) ----
void ULoadingScreenSubsystem::failLoading(FGameplayTag reasonTag, FGameplayTag failCode){
    if(loadingState.phase == E_LoadingPhase::Failed){
        return;   // the dialogue is already up: a second failure (for example a travel failure after a timeout) adds nothing
    }
    const UAwakenLoadingSettings* settings = UAwakenLoadingSettings::get();
    if(loadingState.phase == E_LoadingPhase::Hidden){
        // No cover yet (for example the map failed before showLoading): put one up so the dialogue has a place.
        // The reason's own rule is copied, otherwise the gate list is empty and the cover would lift as soon as Try Again is pressed.
        loadingState = FS_LoadingState();
        loadingState.reason = reasonTag;
        const FS_LoadingReasonRule* rule = settings->findRule(reasonTag);
        if(rule != nullptr){
            loadingState.requiredGates = rule->requiredGates;
            loadingState.timeoutSeconds = rule->timeoutSeconds;
        }
        loadingState.startTime = FPlatformTime::Seconds();
        chooseScreen(reasonTag);
        createCover();
    }
    stopTicker();
    loadingState.phase = E_LoadingPhase::Failed;

    const ULocalizationService* localization = GetGameInstance()->GetSubsystem<ULocalizationService>();
    const FText message = localization != nullptr ? localization->getReasonText(failCode) : FText::FromName(failCode.GetTagName());
    UE_LOG(LogAwakenLoading, Warning, TEXT("Load failed: reason %s, code %s"), *reasonTag.ToString(), *failCode.ToString());

    createFailureWidget(message);
    sendMessage(T_Loading_Failed, reasonTag, failCode);
}

void ULoadingScreenSubsystem::chooseFailureAction(E_LoadingFailChoice choice){
    if(loadingState.phase != E_LoadingPhase::Failed){
        return;
    }
    removeFailureWidget();
    const UAwakenLoadingSettings* settings = UAwakenLoadingSettings::get();
    // Back to Showing with every gate closed: the repeated load must pass all of them again. A failed load never writes a save (B16 3.6).
    loadingState.phase = E_LoadingPhase::Showing;
    loadingState.openGates.Reset();
    loadingState.startTime = FPlatformTime::Seconds();
    groundStableCount = 0;
    if(choice == E_LoadingFailChoice::ReturnToMainMenu){
        // The gates of the failed load can never open now. The Main Menu has no reason of its own (it needs no cover), so wait only for the
        // menu map to load. That keeps the failed world hidden until the menu is up, and a handler that is slow does not leave the cover waiting.
        loadingState.requiredGates.Reset();
        loadingState.requiredGates.AddTag(T_Loading_Gate_MapLoaded);
    }else{
        const FS_LoadingReasonRule* rule = settings->findRule(loadingState.reason);
        if(rule != nullptr && rule->mapAlreadyLoaded){
            loadingState.openGates.AddTag(T_Loading_Gate_MapLoaded);   // no map load will follow for this reason
        }
    }
    const FGameplayTag reason = loadingState.reason;
    startTicker();
    if(choice == E_LoadingFailChoice::TryAgain){
        UE_LOG(LogAwakenLoading, Log, TEXT("Try again: %s"), *reason.ToString());
        sendMessage(T_Loading_RetryRequested, reason);          // Loading.RetryRequested: Game Flow repeats the same reason and calls showLoading again
    }else{
        UE_LOG(LogAwakenLoading, Log, TEXT("Return to main menu requested"));
        sendMessage(T_Loading_ReturnToMenuRequested, reason);   // Loading.ReturnToMenuRequested: Game Flow ends any session and opens the Main Menu map. The cover stays until that map has loaded
    }
}

// ---- The failure dialogue (B16 3.6) ----
void ULoadingScreenSubsystem::createFailureWidget(const FText& message){
    removeFailureWidget();
    const UAwakenLoadingSettings* settings = UAwakenLoadingSettings::get();
    TSubclassOf<ULoadingFailureWidget> failureClass = settings->failureWidgetClass.LoadSynchronous();
    if(failureClass == nullptr){
        UE_LOG(LogAwakenLoading, Error, TEXT("failureWidgetClass is not set in Project Settings, Awaken, Loading Screen. Use Awaken.Loading.Choose to continue."));
        if(IsValid(cover)){
            cover->showNotice(message);   // no dialogue class: the message goes on the cover so it is not lost
        }
        return;
    }

    UObject* host = findLayerHost();
    if(host != nullptr){
        failureWidget = IBPI_LoadingLayerHost::Execute_pushLoadingFailure(host, failureClass);
    }else{
        // Interim path until B17 exists, one layer above the cover. The game instance is the owner, never the subsystem (B16 3.7).
        failureWidget = CreateWidget<ULoadingFailureWidget>(GetGameInstance(), failureClass);
        if(failureWidget != nullptr){
            failureWidget->AddToViewport(settings->interimViewportZOrder + 1);
            failureWidget->ActivateWidget();
        }
    }
    if(failureWidget != nullptr){
        const ULocalizationService* localization = GetGameInstance()->GetSubsystem<ULocalizationService>();
        const FText tryAgainLabel = localization != nullptr ? localization->getText(settings->tryAgainKey) : FText::FromName(settings->tryAgainKey);
        const FText returnToMenuLabel = localization != nullptr ? localization->getText(settings->returnToMenuKey) : FText::FromName(settings->returnToMenuKey);
        failureWidget->showFailure(message, tryAgainLabel, returnToMenuLabel);
    }
}

void ULoadingScreenSubsystem::removeFailureWidget(){
    if(failureWidget == nullptr){
        return;
    }
    UObject* host = findLayerHost();
    if(host != nullptr){
        IBPI_LoadingLayerHost::Execute_popLoadingFailure(host, failureWidget);
    }else if(IsValid(failureWidget)){
        failureWidget->DeactivateWidget();
        failureWidget->RemoveFromParent();
    }
    failureWidget = nullptr;
}

void ULoadingScreenSubsystem::showLoadingNotice(FName textKey){
    const ULocalizationService* localization = GetGameInstance()->GetSubsystem<ULocalizationService>();
    pendingNotice = localization != nullptr ? localization->getText(textKey) : FText::FromName(textKey);
    if(IsValid(cover)){
        cover->showNotice(pendingNotice);
    }
}

// ---- Engine events ----
void ULoadingScreenSubsystem::onPostLoadMap(UWorld* loadedWorld){
    if(loadingState.phase != E_LoadingPhase::Showing && loadingState.phase != E_LoadingPhase::Lifting){
        return;
    }
    createCover();                          // widgets die with the old map (B06 3.2): build the cover again on the new one
    openGate(T_Loading_Gate_MapLoaded);
}

void ULoadingScreenSubsystem::onTravelFailure(UWorld* world, ETravelFailure::Type failureType, const FString& errorString){
    if(!isLoading()){
        return;
    }
    UE_LOG(LogAwakenLoading, Warning, TEXT("Travel failure: %s"), *errorString);
    failLoading(loadingState.reason, T_Loading_FailReason_MapLoadFailed);
}