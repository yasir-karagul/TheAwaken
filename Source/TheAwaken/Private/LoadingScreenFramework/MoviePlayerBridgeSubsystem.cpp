#include "LoadingScreenFramework/MoviePlayerBridgeSubsystem.h"
#include "LoadingScreenFramework/AwakenLoadingSettings.h"
#include "LoadingScreenFramework/LoadingBridgeWidget.h"
#include "LoadingScreenFramework/LoadingScreenSubsystem.h"
#include "LoadingScreenFramework/02Tags/T_LoadingScreenFramework.h"
#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "MoviePlayer.h"

bool UMoviePlayerBridgeSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    return !IsRunningDedicatedServer() && !IsRunningCommandlet() && Super::ShouldCreateSubsystem(outer);
}

void UMoviePlayerBridgeSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    collection.InitializeDependency<ULoadingScreenSubsystem>();   // the cover subsystem exists first
    collection.InitializeDependency<UGameplayMessageSubsystem>();
    UGameplayMessageSubsystem* messages = GetGameInstance()->GetSubsystem<UGameplayMessageSubsystem>();
    if(messages != nullptr){
        finishedHandle = messages->RegisterListener(T_Loading_Finished, this, &UMoviePlayerBridgeSubsystem::onLoadingFinished);   // *Verify* the listener signature against the plugin in 5.8
    }
    preLoadMapHandle = FCoreUObjectDelegates::PreLoadMap.AddUObject(this, &UMoviePlayerBridgeSubsystem::onPreLoadMap);
    postLoadMapHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UMoviePlayerBridgeSubsystem::onPostLoadMap);
}

void UMoviePlayerBridgeSubsystem::Deinitialize(){
    FCoreUObjectDelegates::PreLoadMap.Remove(preLoadMapHandle);
    FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(postLoadMapHandle);
    finishedHandle.Unregister();
    Super::Deinitialize();
}

void UMoviePlayerBridgeSubsystem::onPreLoadMap(const FString& mapName){
    if(!firstMapSeen){
        firstMapSeen = true;   // the game is starting: the engine's own startup screen covers this load
        return;
    }
    if(!IsMoviePlayerEnabled() || GetMoviePlayer() == nullptr){
        return;   // the engine screen is off in editor play sessions. Test this step in a standalone game.
    }
    ULoadingScreenSubsystem* loading = GetGameInstance()->GetSubsystem<ULoadingScreenSubsystem>();
    if(loading == nullptr){
        return;
    }
    TSubclassOf<ULoadingBridgeWidget> widgetClass = UAwakenLoadingSettings::get()->bridgeWidgetClass.LoadSynchronous();
    if(widgetClass == nullptr){
        UE_LOG(LogAwakenLoading, Warning, TEXT("bridgeWidgetClass is not set: the map switch shows the engine default"));
        return;
    }

    // The game instance is the owner. A subsystem has no world, and CreateWidget fails silently with one (B16 3.7).
    bridgeWidget = CreateWidget<ULoadingBridgeWidget>(GetGameInstance(), widgetClass);
    if(bridgeWidget == nullptr){
        return;
    }
    bridgeWidget->showScreen(loading->getBridgePresentation());   // the cover's own screen, or the main screen when no cover is up

    FLoadingScreenAttributes attributes;   // *Verify* the member names against 5.8
    attributes.bAutoCompleteWhenLoadingCompletes = true;   // the engine screen ends by itself; the cover takes over
    attributes.bMoviesAreSkippable = false;
    attributes.bWaitForManualStop = false;
    attributes.WidgetLoadingScreen = bridgeWidget->TakeWidget();
    GetMoviePlayer()->SetupLoadingScreen(attributes);
    UE_LOG(LogAwakenLoading, Log, TEXT("Engine loading screen set up for %s"), *mapName);
}

void UMoviePlayerBridgeSubsystem::onPostLoadMap(UWorld* loadedWorld){
    UE_LOG(LogAwakenLoading, Verbose, TEXT("PostLoadMap: the engine screen completes on its own"));
}

void UMoviePlayerBridgeSubsystem::onLoadingFinished(FGameplayTag channel, const FS_LoadingMessage& message){
    bridgeWidget = nullptr;   // the cover is gone for good, so release the bridge widget
}
