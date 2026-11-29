#include "CinematicFramework/CinematicSubsystem.h"
#include "CinematicFramework/CinematicRelayComponent.h"
#include "CinematicFramework/DA_CinematicScene.h"
#include "CinematicFramework/02Tags/T_CinematicFramework.h"
#include "CinematicFramework/03Interfaces/BPI_OpeningSceneState.h"
#include "AbilityActionFramework/02Tags/T_AbilityActionFramework.h"
#include "DialogueFramework/02Tags/T_DialogueFramework.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "Engine/AssetManager.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "LevelSequence.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "MovieSceneSequencePlaybackSettings.h"

DEFINE_LOG_CATEGORY(LogAwakenCinematic);

namespace{
    // PROPOSED. Code constants until a Cinematic settings asset exists (Doc00 2.7).
    constexpr float pendingRetrySeconds = 1.0f;
    // Host: how long the player's machine may take to confirm it is playing (network plus the asynchronous load) before the record closes (decision 21).
    constexpr float startLimitSeconds = 20.0f;
    // Host: an end report this much earlier than the scene length is refused (decision 21). It covers the network difference between the two reports.
    constexpr float earlyReportToleranceSeconds = 1.0f;
    // Player's machine: how long to wait for the PlayerState of a joining client, in steps (decision 20).
    constexpr float playerStateRetrySeconds = 0.1f;
    constexpr int32 playerStateMaxAttempts = 50;
    // The blocking input context (Step 10e) and its priority, above every project context (decision 6). Use your own folder.
    const TCHAR* sceneBlockContextPath = TEXT("/Game/Awaken/Cinematics/Input/IMC_SceneBlock.IMC_SceneBlock");
    constexpr int32 sceneBlockPriority = 10000;

#if !UE_BUILD_SHIPPING
    // Dev only (tests 5, 8 and 9 of Dev Tools and Testing). Each variable lasts for the whole editor process: set it back to 0 when the test is over.
    // With 1 the player's machine never reports the end, so the host safety clock can be tested.
    TAutoConsoleVariable<int32> cvarSuppressEndReport(TEXT("Awaken.Scene.SuppressEndReport"), 0, TEXT("1 = never send the scene end report to the host (tests the safety limit)."), ECVF_Cheat);
    // With 1 the player's machine never confirms it is playing, so the host start limit can be tested.
    TAutoConsoleVariable<int32> cvarSuppressPlayingReport(TEXT("Awaken.Scene.SuppressPlayingReport"), 0, TEXT("1 = never send the scene playing confirmation to the host (tests the start limit)."), ECVF_Cheat);
    // With 1 every local playback fails at once, so the failure report can be tested.
    TAutoConsoleVariable<int32> cvarFailPlayback(TEXT("Awaken.Scene.FailPlayback"), 0, TEXT("1 = every local scene playback fails at once (tests the failure report)."), ECVF_Cheat);
#endif
}

UCinematicSubsystem* UCinematicSubsystem::get(const UObject* worldContext){
    const UWorld* world = GEngine ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return world ? world->GetSubsystem<UCinematicSubsystem>() : nullptr;
}

bool UCinematicSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    const UWorld* world = Cast<UWorld>(outer);
    return world && world->IsGameWorld() && Super::ShouldCreateSubsystem(outer);
}

void UCinematicSubsystem::Deinitialize(){
    tearingDown = true;
    clearAllRecords();
    clearLocalState();
    Super::Deinitialize();
}

bool UCinematicSubsystem::isAuthority() const{
    const UWorld* world = GetWorld();
    return world && world->GetNetMode() != NM_Client;
}

FString UCinematicSubsystem::roleName() const{
    const UWorld* world = GetWorld();
    if(!world){
        return TEXT("Offline");
    }
    if(world->GetNetMode() == NM_Client){
        return TEXT("Client");
    }
    if(world->GetNetMode() == NM_Standalone){
        return TEXT("Offline");
    }
    return TEXT("Host");
}

bool UCinematicSubsystem::isLocalPlayer(const APlayerState* player) const{
    const APlayerController* controller = player != nullptr ? player->GetPlayerController() : nullptr;
    return controller != nullptr && controller->IsLocalController();
}

UCinematicRelayComponent* UCinematicSubsystem::getRelay(const APlayerState* player) const{
    APlayerController* controller = player != nullptr ? player->GetPlayerController() : nullptr;
    return controller != nullptr ? controller->FindComponentByClass<UCinematicRelayComponent>() : nullptr;
}

UAbilitySystemComponent* UCinematicSubsystem::getAbilitySystem(const APlayerState* player) const{
    const IAbilitySystemInterface* owner = Cast<IAbilitySystemInterface>(player);
    return owner != nullptr ? owner->GetAbilitySystemComponent() : nullptr;
}

const UDA_CinematicScene* UCinematicSubsystem::resolveScene(const FGameplayTag& sceneTag, FGameplayTag& failReason){
    if(const TObjectPtr<UDA_CinematicScene>* cached = sceneCache.Find(sceneTag)){
        if(cached->Get() != nullptr){
            return cached->Get();
        }
    }
    const FPrimaryAssetId assetId = UDA_CinematicScene::makeAssetId(sceneTag);
    const FSoftObjectPath path = assetId.IsValid() ? UAssetManager::Get().GetPrimaryAssetPath(assetId) : FSoftObjectPath();
    if(!path.IsValid()){
        failReason = T_Cinematic_FailReason_UnregisteredSceneTag;
        return nullptr;
    }
    UDA_CinematicScene* scene = Cast<UDA_CinematicScene>(path.TryLoad());
    if(scene == nullptr || scene->levelSequence.IsNull()){
        failReason = T_Cinematic_FailReason_SceneAssetUnresolved;
        return nullptr;
    }
    sceneCache.Add(sceneTag, scene);
    return scene;
}

// Decision 16: the actors a scene takes over are the placed actors that carry the Actor Tag equal to the scene tag string.
void UCinematicSubsystem::collectSceneActors(const FGameplayTag& sceneTag, TArray<TWeakObjectPtr<AActor>>& actors) const{
    TArray<AActor*> found;
    UGameplayStatics::GetAllActorsWithTag(GetWorld(), sceneTag.GetTagName(), found);
    for(AActor* actor : found){
        actors.Add(actor);
    }
}

void UCinematicSubsystem::raiseSceneMessage(const FGameplayTag& channel, const FGameplayTag& sceneTag, const FGameplayTag& sourceTag, const TArray<TWeakObjectPtr<AActor>>& actors, APlayerState* player) const{
    if(tearingDown){
        return;
    }
    FS_CinematicSceneMessage message;
    message.sceneTag = sceneTag;
    message.sourceTag = sourceTag;
    message.player = player;
    for(const TWeakObjectPtr<AActor>& actor : actors){
        if(actor.IsValid()){
            message.actors.Add(actor.Get());
        }
    }
    UGameplayMessageSubsystem::Get(this).BroadcastMessage(channel, message);
}

// ---------------------------------------------------------------------------------------------
// Host
// ---------------------------------------------------------------------------------------------

FS_CinematicResult UCinematicSubsystem::playScene(const FGameplayTag& sceneTag, APlayerState* player, const FGameplayTag& sourceTag){
    FS_CinematicResult result;
    // 1. Checks. Fail-fast, nothing is changed (Doc02 6).
    if(!isAuthority()){
        result.failReason = T_Cinematic_FailReason_NotAuthority;
        return result;
    }
    UCinematicRelayComponent* relay = getRelay(player);
    if(relay == nullptr){
        result.failReason = T_Cinematic_FailReason_InvalidPlayer;
        return result;
    }
    FGameplayTag failReason;
    const UDA_CinematicScene* scene = resolveScene(sceneTag, failReason);
    if(scene == nullptr){
        result.failReason = failReason;
        UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] playScene refused: %s for %s"), *roleName(), *failReason.ToString(), *sceneTag.ToString());
        return result;
    }
    TArray<TWeakObjectPtr<AActor>> sceneActors;
    collectSceneActors(sceneTag, sceneActors);
    const TWeakObjectPtr<APlayerState> key(player);
    if(records.Contains(key)){
        result.failReason = T_Cinematic_FailReason_AlreadyPlaying;
    }else if(isPlayerBusy(player) || isAnyActorInScene(sceneActors)){
        // Busy: a conversation is open, or another player's scene already holds one of the NPCs this scene lists (Doc R17 3.4, decision 10).
        result.failReason = T_Cinematic_FailReason_Busy;
    }
    if(result.failReason.IsValid()){
        // A start check refused: keep one transient request and play it when the player is free (Doc R17 4).
        keepPending(player, sceneTag, sourceTag);
        UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] playScene refused: %s for %s, request kept"), *roleName(), *result.failReason.ToString(), *sceneTag.ToString());
        return result;
    }
    // 2. State changes, last.
    openRecord(player, *scene, sceneTag, sourceTag, sceneActors);
    relay->clientPlayScene(sceneTag, sourceTag);
    result.success = true;
    return result;
}

void UCinematicSubsystem::stopScene(APlayerState* player){
    if(!isAuthority()){
        return;
    }
    closeRecord(player, E_CinematicEndCause::HostStopped);
}

bool UCinematicSubsystem::isPlayerInScene(const APlayerState* player) const{
    return records.Contains(TWeakObjectPtr<APlayerState>(const_cast<APlayerState*>(player)));
}

bool UCinematicSubsystem::isPlayerBusy(const APlayerState* player) const{
    const UAbilitySystemComponent* abilitySystem = getAbilitySystem(player);
    return abilitySystem != nullptr && abilitySystem->HasMatchingGameplayTag(T_Dialogue_State_Active);
}

// Decision 10, Doc R17 3.4: a second scene that lists an NPC that another open record already lists waits.
bool UCinematicSubsystem::isAnyActorInScene(const TArray<TWeakObjectPtr<AActor>>& actors) const{
    for(const TPair<TWeakObjectPtr<APlayerState>, FS_CinematicSceneRecord>& entry : records){
        for(const TWeakObjectPtr<AActor>& actor : actors){
            if(actor.IsValid() && entry.Value.actors.Contains(actor)){
                return true;
            }
        }
    }
    return false;
}

// Decision 7. A replicated, counted loose tag: every add is matched by exactly one remove, because only openRecord adds and only closeRecord removes.
// Returns true when the tag was added, so closeRecord knows whether there is anything to remove.
bool UCinematicSubsystem::setProtection(APlayerState* player, bool on){
    UAbilitySystemComponent* abilitySystem = getAbilitySystem(player);
    if(abilitySystem == nullptr){
        UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] no Ability System Component for %s: the scene gives no damage protection"), *roleName(), player != nullptr ? *player->GetPlayerName() : TEXT("null"));
        return false;
    }
    // UE 5.8 has no (Add|Remove)ReplicatedLooseGameplayTag. Same pattern as the low-health tag in VitalsRegenComponent: the loose tag is the host's
    // state and the minimal replication tag carries it to the clients (the Ability System is in Mixed mode). Every add still has exactly one remove.
    if(on){
        abilitySystem->AddLooseGameplayTag(T_Player_State_Incapacitated);
        abilitySystem->AddMinimalReplicationGameplayTag(T_Player_State_Incapacitated);
    }else{
        abilitySystem->RemoveLooseGameplayTag(T_Player_State_Incapacitated);
        abilitySystem->RemoveMinimalReplicationGameplayTag(T_Player_State_Incapacitated);
    }
    return true;
}

void UCinematicSubsystem::openRecord(APlayerState* player, const UDA_CinematicScene& scene, const FGameplayTag& sceneTag, const FGameplayTag& sourceTag, const TArray<TWeakObjectPtr<AActor>>& actors){
    FS_CinematicSceneRecord record;
    record.sceneTag = sceneTag;
    record.sourceTag = sourceTag;
    record.startRealSeconds = FPlatformTime::Seconds();
    record.actors = actors;
    record.lengthSeconds = scene.lengthSeconds;
    // Doc R17 3.2 d: the safety limit is the scene length plus a margin, both data. The clock starts when the player's machine confirms it is playing (decision 21).
    record.limitSeconds = scene.lengthSeconds + scene.safetyMarginSeconds;
    record.skippable = scene.skippable;
    record.protectionGranted = setProtection(player, true);
    const TWeakObjectPtr<APlayerState> key(player);
    // Until the confirmation arrives a longer fixed limit runs, so a record can never wait for ever.
    GetWorld()->GetTimerManager().SetTimer(record.safetyTimer, FTimerDelegate::CreateUObject(this, &UCinematicSubsystem::onStartTimeout, key), startLimitSeconds, false);
    records.Add(key, record);
    // "Server, then local" (Index A89) without a double: a host that plays its own scene raises once, in playLocalScene.
    if(!isLocalPlayer(player)){
        raiseSceneMessage(T_Cinematic_SceneStarted, sceneTag, sourceTag, record.actors, player);
    }
    UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] scene %s started for %s (source %s, protection %d, start limit %.1f s)"), *roleName(), *sceneTag.ToString(), *player->GetPlayerName(), *sourceTag.ToString(), record.protectionGranted ? 1 : 0, startLimitSeconds);
}

void UCinematicSubsystem::closeRecord(APlayerState* player, E_CinematicEndCause cause){
    const TWeakObjectPtr<APlayerState> key(player);
    const FS_CinematicSceneRecord* found = records.Find(key);
    if(found == nullptr){
        return;
    }
    // Copy first, then remove, so nothing a listener does can reach a half-closed record.
    FS_CinematicSceneRecord closed = *found;
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(closed.safetyTimer);
    }
    records.Remove(key);
    if(closed.protectionGranted){
        setProtection(player, false);
    }
    // Doc R17 section 6: only a finished scene counts. A player who left, a failed playback and a missing confirmation play it again.
    if(causeSetsOpeningSceneDone(cause) && closed.sourceTag == T_Cinematic_Source_Start && player != nullptr && player->GetClass()->ImplementsInterface(UBPI_OpeningSceneState::StaticClass())){
        IBPI_OpeningSceneState::Execute_setOpeningSceneDone(player, true);
        UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] OpeningSceneDone set for %s"), *roleName(), *player->GetPlayerName());
    }
    if(!isLocalPlayer(player)){
        raiseSceneMessage(T_Cinematic_SceneEnded, closed.sceneTag, closed.sourceTag, closed.actors, player);
    }
    // The player's machine may still be playing in every case except the three where it already ended or is gone (Doc R17 3.2 d, decision 18).
    const bool machineAlreadyEnded = cause == E_CinematicEndCause::ClientReport || cause == E_CinematicEndCause::PlaybackFailed || cause == E_CinematicEndCause::PlayerLeft;
    if(!machineAlreadyEnded && !tearingDown){
        if(UCinematicRelayComponent* relay = getRelay(player)){
            relay->clientStopScene();
        }
    }
    UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] scene %s closed for %s after %.1f s, cause %d"), *roleName(), *closed.sceneTag.ToString(), player != nullptr ? *player->GetPlayerName() : TEXT("null"), FPlatformTime::Seconds() - closed.startRealSeconds, static_cast<int32>(cause));
    // Any closing record can free a waiting request of another player (a shared NPC, decision 10), so every waiting request is tried.
    if(!tearingDown){
        retryAllPending();
    }
}

void UCinematicSubsystem::onSafetyLimit(TWeakObjectPtr<APlayerState> player){
    UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] safety limit reached: no end report arrived"), *roleName());
    closeRecord(player.Get(), E_CinematicEndCause::TimeLimit);
}

// Decision 21: the player's machine never confirmed it is playing. The record closes, and the scene does not count as seen.
void UCinematicSubsystem::onStartTimeout(TWeakObjectPtr<APlayerState> player){
    UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] start limit reached: the player's machine never confirmed it is playing"), *roleName());
    closeRecord(player.Get(), E_CinematicEndCause::StartTimeout);
}

// Doc02 19.6: the host validates what a client sends. The confirmation must match an open record of that player and its scene.
// It starts the safety clock (decision 21). A late or duplicate confirmation finds no record, or one already confirmed, and is ignored.
void UCinematicSubsystem::handleClientPlaying(APlayerState* player, const FGameplayTag& sceneTag){
    if(!isAuthority()){
        return;
    }
    const TWeakObjectPtr<APlayerState> key(player);
    FS_CinematicSceneRecord* record = records.Find(key);
    if(record == nullptr || record->sceneTag != sceneTag || record->playingConfirmed){
        UE_LOG(LogAwakenCinematic, Verbose, TEXT("[%s] playing confirmation without a matching open record: ignored"), *roleName());
        return;
    }
    record->playingConfirmed = true;
    record->playingRealSeconds = FPlatformTime::Seconds();
    // The same handle now holds the safety clock instead of the start limit.
    FTimerManager& timers = GetWorld()->GetTimerManager();
    timers.ClearTimer(record->safetyTimer);
    timers.SetTimer(record->safetyTimer, FTimerDelegate::CreateUObject(this, &UCinematicSubsystem::onSafetyLimit, key), record->limitSeconds, false);
    UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] scene %s is playing for %s, safety limit %.1f s"), *roleName(), *sceneTag.ToString(), *player->GetPlayerName(), record->limitSeconds);
}

// Doc02 19.6: the report must match an open record of that player and its scene. A late or duplicate report finds no record and is ignored.
void UCinematicSubsystem::handleClientReport(APlayerState* player, const FGameplayTag& sceneTag, bool failed){
    if(!isAuthority()){
        return;
    }
    const FS_CinematicSceneRecord* record = records.Find(TWeakObjectPtr<APlayerState>(player));
    if(record == nullptr){
        UE_LOG(LogAwakenCinematic, Verbose, TEXT("[%s] end report with no open record: ignored"), *roleName());
        return;
    }
    if(record->sceneTag != sceneTag){
        UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] end report names %s but the record is %s: refused"), *roleName(), *sceneTag.ToString(), *record->sceneTag.ToString());
        return;
    }
    if(failed){
        // A failure is accepted at any time. It closes the record and never counts as a finished scene (decision 18).
        closeRecord(player, E_CinematicEndCause::PlaybackFailed);
        return;
    }
    if(!record->playingConfirmed){
        UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] end report before the playing confirmation: refused"), *roleName());
        return;
    }
    const double secondsSincePlaying = FPlatformTime::Seconds() - record->playingRealSeconds;
    if(isEndReportTooEarly(record->skippable, secondsSincePlaying, record->lengthSeconds)){
        // A report that arrives long before the scene can have ended would skip a scene that is not skippable (decision 21).
        UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] end report after %.1f s of a %.1f s scene: refused as too early"), *roleName(), secondsSincePlaying, record->lengthSeconds);
        return;
    }
    closeRecord(player, E_CinematicEndCause::ClientReport);
}

void UCinematicSubsystem::handlePlayerLeft(APlayerState* player){
    if(!isAuthority()){
        return;
    }
    pending.Remove(TWeakObjectPtr<APlayerState>(player));
    closeRecord(player, E_CinematicEndCause::PlayerLeft);
}

void UCinematicSubsystem::clearAllRecords(){
    // Drop every waiting request first, so a closing record cannot start the request of another player in the middle of the clear.
    pending.Empty();
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(pendingTimer);
    }
    TArray<TWeakObjectPtr<APlayerState>> keys;
    records.GetKeys(keys);
    for(const TWeakObjectPtr<APlayerState>& key : keys){
        closeRecord(key.Get(), E_CinematicEndCause::WorldCleared);
    }
    // closeRecord cannot find a record whose player is already gone, so nothing may stay behind. Its clock must not stay behind either.
    if(UWorld* world = GetWorld()){
        for(TPair<TWeakObjectPtr<APlayerState>, FS_CinematicSceneRecord>& entry : records){
            world->GetTimerManager().ClearTimer(entry.Value.safetyTimer);
        }
    }
    records.Empty();
}

// Doc R17 3.2 and Doc R11 3.6: a host change, a load, a join or a travel clears the local scene state. Nothing is reported to the host.
void UCinematicSubsystem::clearLocalState(){
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(playerStateTimer);
    }
    if(localActive){
        finishLocalScene(E_CinematicEndCause::WorldCleared);
    }
}

// Doc R17 section 6: only a client report or the safety limit counts as a finished scene.
bool UCinematicSubsystem::causeSetsOpeningSceneDone(E_CinematicEndCause cause){
    return cause == E_CinematicEndCause::ClientReport || cause == E_CinematicEndCause::TimeLimit;
}

// Decision 21: a scene that is not skippable cannot be over before its length has passed, less a tolerance for the network.
bool UCinematicSubsystem::isEndReportTooEarly(bool skippable, double secondsSincePlaying, float lengthSeconds){
    return !skippable && secondsSincePlaying < static_cast<double>(lengthSeconds) - earlyReportToleranceSeconds;
}

bool UCinematicSubsystem::isScenePlaying() const{
    return localActive;
}

// ---- the one transient request per player (Doc R17 4, Index A108 S6-F05) ----

void UCinematicSubsystem::keepPending(APlayerState* player, const FGameplayTag& sceneTag, const FGameplayTag& sourceTag){
    const TWeakObjectPtr<APlayerState> key(player);
    if(pending.Contains(key)){
        UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] a request is already waiting for this player: %s is dropped"), *roleName(), *sceneTag.ToString());
        return;
    }
    FS_CinematicPendingRequest request;
    request.sceneTag = sceneTag;
    request.sourceTag = sourceTag;
    pending.Add(key, request);
    // Short-lived: this timer runs only while a request waits (Doc02 5).
    FTimerManager& timers = GetWorld()->GetTimerManager();
    if(!timers.IsTimerActive(pendingTimer)){
        timers.SetTimer(pendingTimer, this, &UCinematicSubsystem::onPendingTimer, pendingRetrySeconds, true);
    }
}

void UCinematicSubsystem::retryPending(const TWeakObjectPtr<APlayerState>& key){
    const FS_CinematicPendingRequest* request = pending.Find(key);
    if(request == nullptr){
        return;
    }
    APlayerState* player = key.Get();
    if(player == nullptr){
        pending.Remove(key);
        return;
    }
    if(records.Contains(key) || isPlayerBusy(player)){
        return;   // still not free
    }
    const FS_CinematicPendingRequest copy = *request;
    pending.Remove(key);
    // A new refusal keeps the request again inside playScene.
    playScene(copy.sceneTag, player, copy.sourceTag);
}

// Any record that closes can free a waiting request of another player (a shared NPC, decision 10), so every request is tried.
void UCinematicSubsystem::retryAllPending(){
    TArray<TWeakObjectPtr<APlayerState>> keys;
    pending.GetKeys(keys);
    for(const TWeakObjectPtr<APlayerState>& key : keys){
        retryPending(key);
    }
}

void UCinematicSubsystem::onPendingTimer(){
    retryAllPending();
    if(pending.IsEmpty()){
        GetWorld()->GetTimerManager().ClearTimer(pendingTimer);
    }
}

// ---------------------------------------------------------------------------------------------
// The player's machine
// ---------------------------------------------------------------------------------------------

void UCinematicSubsystem::playLocalScene(const FGameplayTag& sceneTag, const FGameplayTag& sourceTag, APlayerController* controller){
    const UWorld* world = GetWorld();
    if(world == nullptr || world->GetNetMode() == NM_DedicatedServer || controller == nullptr){
        return;   // a dedicated server never plays a scene (Doc R17 5)
    }
    if(localActive){
        // The host refuses AlreadyPlaying, so a second start here is a bug. Starting again would orphan the first sequence.
        UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] start of %s ignored: %s is still playing"), *roleName(), *sceneTag.ToString(), *localSceneTag.ToString());
        return;
    }
    localActive = true;
    localSceneTag = sceneTag;
    localSourceTag = sourceTag;
    localController = controller;
    localPlayerState.Reset();
    localActors.Reset();
    collectSceneActors(sceneTag, localActors);
    playerStateAttempts = 0;
    tryBeginLocalScene();
}

// Decision 20: a joining client may not have its PlayerState yet. Try again in short steps, then give up and report a failure.
void UCinematicSubsystem::tryBeginLocalScene(){
    UWorld* world = GetWorld();
    const APlayerController* controller = localController.Get();
    if(!localActive || world == nullptr || controller == nullptr){
        finishLocalScene(E_CinematicEndCause::PlaybackFailed);
        return;
    }
    if(controller->PlayerState == nullptr){
        if(playerStateAttempts >= playerStateMaxAttempts){
            UE_LOG(LogAwakenCinematic, Error, TEXT("[%s] no PlayerState arrived for scene %s: playback failed"), *roleName(), *localSceneTag.ToString());
            finishLocalScene(E_CinematicEndCause::PlaybackFailed);
            return;
        }
        ++playerStateAttempts;
        world->GetTimerManager().SetTimer(playerStateTimer, this, &UCinematicSubsystem::tryBeginLocalScene, playerStateRetrySeconds, false);
        return;
    }
    localPlayerState = controller->PlayerState.Get();

    FGameplayTag failReason;
    const UDA_CinematicScene* scene = resolveScene(localSceneTag, failReason);
    if(scene == nullptr){
        // The host found the asset, this machine did not. Report a failure at once instead of leaving the host to wait for its limit.
        UE_LOG(LogAwakenCinematic, Error, TEXT("[%s] scene asset %s did not resolve here: %s"), *roleName(), *localSceneTag.ToString(), *failReason.ToString());
        finishLocalScene(E_CinematicEndCause::PlaybackFailed);
        return;
    }
    beginLocalScene(*scene);
}

void UCinematicSubsystem::beginLocalScene(const UDA_CinematicScene& scene){
    lockLocalInput(localController.Get());
    raiseSceneMessage(T_Cinematic_SceneStarted, localSceneTag, localSourceTag, localActors, localPlayerState.Get());

    // Do not block the game thread on a large sequence. The input is already locked and the player is protected on the host.
    const UDA_CinematicScene* scenePtr = &scene;
    const FGameplayTag expectedTag = localSceneTag;
    sequenceLoadHandle = UAssetManager::Get().GetStreamableManager().RequestAsyncLoad(scene.levelSequence.ToSoftObjectPath(), FStreamableDelegate::CreateWeakLambda(this, [this, scenePtr, expectedTag](){
        if(!localActive || localSceneTag != expectedTag){
            return;   // the scene was stopped while it loaded
        }
        startPlayback(*scenePtr);
    }));
}

void UCinematicSubsystem::startPlayback(const UDA_CinematicScene& scene){
    UWorld* world = GetWorld();
    ULevelSequence* sequence = scene.levelSequence.Get();
    if(world == nullptr || sequence == nullptr){
        UE_LOG(LogAwakenCinematic, Error, TEXT("[%s] the Level Sequence of %s did not load"), *roleName(), *localSceneTag.ToString());
        finishLocalScene(E_CinematicEndCause::PlaybackFailed);
        return;
    }
#if !UE_BUILD_SHIPPING
    if(cvarFailPlayback.GetValueOnGameThread() != 0){
        UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] playback failure forced by Awaken.Scene.FailPlayback"), *roleName());
        finishLocalScene(E_CinematicEndCause::PlaybackFailed);
        return;
    }
#endif
    FMovieSceneSequencePlaybackSettings settings;
    settings.bAutoPlay = false;
    settings.bPauseAtEnd = false;
    // Input and the HUD are ours (lockLocalInput, Doc B17), so the sequence's own switches stay off.
    ALevelSequenceActor* sequenceActor = nullptr;
    ULevelSequencePlayer* sequencePlayer = ULevelSequencePlayer::CreateLevelSequencePlayer(world, sequence, settings, sequenceActor);
    if(sequencePlayer == nullptr || sequenceActor == nullptr){
        UE_LOG(LogAwakenCinematic, Error, TEXT("[%s] could not create a sequence player for %s"), *roleName(), *localSceneTag.ToString());
        finishLocalScene(E_CinematicEndCause::PlaybackFailed);
        return;
    }
    // Playback is local presentation and is never replicated (Doc R17 5, decision 15).
    sequenceActor->SetReplicates(false);
    sequenceActor->bReplicatePlayback = false;
    localSequenceActor = sequenceActor;
    localSequencePlayer = sequencePlayer;
    localSequencePlayer->OnFinished.AddDynamic(this, &UCinematicSubsystem::onSequenceFinished);
    localSequencePlayer->Play();
    UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] playing %s"), *roleName(), *localSceneTag.ToString());

    // Tell the host the scene is playing: its safety clock starts now (decision 21).
#if !UE_BUILD_SHIPPING
    if(cvarSuppressPlayingReport.GetValueOnGameThread() != 0){
        UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] playing confirmation suppressed by Awaken.Scene.SuppressPlayingReport"), *roleName());
        return;
    }
#endif
    if(const APlayerController* controller = localController.Get()){
        if(UCinematicRelayComponent* relay = controller->FindComponentByClass<UCinematicRelayComponent>()){
            relay->serverReportScenePlaying(localSceneTag);
        }
    }
}

// The sequence reached its end. Tell the host (Doc R17 3.2 a).
void UCinematicSubsystem::onSequenceFinished(){
    finishLocalScene(E_CinematicEndCause::ClientReport);
}

// The host asked for the stop. It already closed its record, so nothing is reported back.
void UCinematicSubsystem::stopLocalScene(){
    finishLocalScene(E_CinematicEndCause::HostStopped);
}

void UCinematicSubsystem::finishLocalScene(E_CinematicEndCause cause){
    if(!localActive){
        return;
    }
    // Only a normal end and a failure are reported. A stop the host asked for, a cleared state and a teardown are not.
    const bool failed = cause == E_CinematicEndCause::PlaybackFailed;
    const bool reportToHost = !tearingDown && (failed || cause == E_CinematicEndCause::ClientReport);
    // Copy what the end message needs, then clear the state, so nothing a listener does can see a half-ended scene.
    const FGameplayTag sceneTag = localSceneTag;
    const FGameplayTag sourceTag = localSourceTag;
    const TArray<TWeakObjectPtr<AActor>> actors = localActors;
    APlayerState* player = localPlayerState.Get();
    APlayerController* controller = localController.Get();

    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(playerStateTimer);
    }
    if(sequenceLoadHandle.IsValid()){
        sequenceLoadHandle->CancelHandle();
        sequenceLoadHandle.Reset();
    }
    if(localSequencePlayer != nullptr){
        localSequencePlayer->OnFinished.RemoveAll(this);
        localSequencePlayer->Stop();
        localSequencePlayer = nullptr;
    }
    if(localSequenceActor != nullptr){
        localSequenceActor->Destroy();
        localSequenceActor = nullptr;
    }
    unlockLocalInput(controller);
    localActive = false;
    localSceneTag = FGameplayTag();
    localSourceTag = FGameplayTag();
    localController.Reset();
    localPlayerState.Reset();
    localActors.Reset();

    // Last: the Camera takes the view back on this message (Doc B04 amendment). Nothing is raised when the scene never started here (no PlayerState arrived).
    if(player != nullptr){
        raiseSceneMessage(T_Cinematic_SceneEnded, sceneTag, sourceTag, actors, player);
    }
    UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] scene %s ended locally, cause %d, report to host: %d"), *roleName(), *sceneTag.ToString(), static_cast<int32>(cause), reportToHost ? 1 : 0);

#if !UE_BUILD_SHIPPING
    if(cvarSuppressEndReport.GetValueOnGameThread() != 0){
        UE_LOG(LogAwakenCinematic, Warning, TEXT("[%s] end report suppressed by Awaken.Scene.SuppressEndReport"), *roleName());
        return;
    }
#endif
    if(reportToHost && controller != nullptr){
        if(UCinematicRelayComponent* relay = controller->FindComponentByClass<UCinematicRelayComponent>()){
            relay->serverReportSceneEnded(sceneTag, failed);
        }
    }
}

// ---- input lock (decision 6). The only two functions that know how the lock works. ----
// Doc B17's Scene input mode replaces these two bodies when LocalUIManager exists. The blocking context is made in Step 10e.

void UCinematicSubsystem::lockLocalInput(APlayerController* controller){
    if(controller == nullptr || localLocked){
        return;
    }
    UEnhancedInputLocalPlayerSubsystem* input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(controller->GetLocalPlayer());
    if(input != nullptr){
        // One blocking context at a high priority. It consumes the keys it lists, and every other context is left exactly as it is.
        localBlockContext = LoadObject<UInputMappingContext>(nullptr, sceneBlockContextPath);
        if(localBlockContext != nullptr){
            input->AddMappingContext(localBlockContext, sceneBlockPriority);
        }else{
            UE_LOG(LogAwakenCinematic, Error, TEXT("[%s] the blocking input context %s did not load: the scene locks move and look only"), *roleName(), sceneBlockContextPath);
        }
    }
    // Both are counted by the engine, so each call here is matched by one in unlockLocalInput.
    controller->SetIgnoreMoveInput(true);
    controller->SetIgnoreLookInput(true);
    localLocked = true;
    UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] input locked"), *roleName());
}

void UCinematicSubsystem::unlockLocalInput(APlayerController* controller){
    if(!localLocked){
        return;
    }
    localLocked = false;
    if(controller != nullptr){
        UEnhancedInputLocalPlayerSubsystem* input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(controller->GetLocalPlayer());
        if(input != nullptr && localBlockContext != nullptr){
            input->RemoveMappingContext(localBlockContext);
        }
        controller->SetIgnoreMoveInput(false);
        controller->SetIgnoreLookInput(false);
    }
    localBlockContext = nullptr;
    UE_LOG(LogAwakenCinematic, Log, TEXT("[%s] input unlocked"), *roleName());
}

// ---- cue points (Doc R17 3.1) ----

void UCinematicSubsystem::reportCuePoint(FGameplayTag cueTag){
    if(!localActive){
        UE_LOG(LogAwakenCinematic, Verbose, TEXT("[%s] cue point %s ignored: no scene is playing here"), *roleName(), *cueTag.ToString());
        return;
    }
    FS_CinematicCuePointMessage message;
    message.cueTag = cueTag;
    message.sceneTag = localSceneTag;
    message.player = localPlayerState.Get();
    UGameplayMessageSubsystem::Get(this).BroadcastMessage(T_Cinematic_CuePointReached, message);
}