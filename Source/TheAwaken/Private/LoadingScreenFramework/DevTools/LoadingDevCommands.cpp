#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameplayTagsManager.h"
#include "LoadingScreenFramework/LoadingScreenSubsystem.h"

#if !UE_BUILD_SHIPPING

namespace{

    ULoadingScreenSubsystem* devFindLoading(UWorld* world){
        UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
        return gameInstance != nullptr ? gameInstance->GetSubsystem<ULoadingScreenSubsystem>() : nullptr;
    }

    /** Accepts the short name (MenuToWorld) or the full tag string. */
    FGameplayTag devMakeLoadingTag(const TCHAR* root, const FString& text){
        const FString full = text.StartsWith(TEXT("Loading.")) ? text : FString(root) + text;
        return UGameplayTagsManager::Get().RequestGameplayTag(FName(*full), false);
    }

    void devShowLoadingCommand(const TArray<FString>& arguments, UWorld* world){
        ULoadingScreenSubsystem* loading = devFindLoading(world);
        const FGameplayTag reason = arguments.Num() > 0 ? devMakeLoadingTag(TEXT("Loading.Reason."), arguments[0]) : FGameplayTag();
        if(loading == nullptr || !reason.IsValid()){
            UE_LOG(LogAwakenLoading, Warning, TEXT("Awaken.Loading.Show <reason>, for example MenuToWorld"));
            return;
        }
        loading->showLoading(reason);
    }

    void devOpenLoadingGateCommand(const TArray<FString>& arguments, UWorld* world){
        ULoadingScreenSubsystem* loading = devFindLoading(world);
        const FGameplayTag gate = arguments.Num() > 0 ? devMakeLoadingTag(TEXT("Loading.Gate."), arguments[0]) : FGameplayTag();
        if(loading == nullptr || !gate.IsValid()){
            UE_LOG(LogAwakenLoading, Warning, TEXT("Awaken.Loading.OpenGate <gate>, for example PawnReady"));
            return;
        }
        loading->openGate(gate);
    }

    void devFailLoadingCommand(const TArray<FString>& arguments, UWorld* world){
        ULoadingScreenSubsystem* loading = devFindLoading(world);
        const FGameplayTag code = arguments.Num() > 0 ? devMakeLoadingTag(TEXT("Loading.FailReason."), arguments[0]) : FGameplayTag();
        if(loading == nullptr || !code.IsValid()){
            UE_LOG(LogAwakenLoading, Warning, TEXT("Awaken.Loading.Fail <failReason>, for example GateTimeout"));
            return;
        }
        loading->failLoading(loading->getState().reason, code);
    }

    void devChooseLoadingCommand(const TArray<FString>& arguments, UWorld* world){
        ULoadingScreenSubsystem* loading = devFindLoading(world);
        if(loading == nullptr || arguments.Num() < 1){
            return;
        }
        loading->chooseFailureAction(arguments[0].Equals(TEXT("TryAgain"), ESearchCase::IgnoreCase) ? E_LoadingFailChoice::TryAgain : E_LoadingFailChoice::ReturnToMainMenu);
    }

    void devLoadingStatusCommand(const TArray<FString>& arguments, UWorld* world){
        ULoadingScreenSubsystem* loading = devFindLoading(world);
        if(loading == nullptr || !loading->isLoading()){
            UE_LOG(LogAwakenLoading, Log, TEXT("Status: no cover is up"));
            return;
        }
        const FS_LoadingState state = loading->getState();
        FString missing;
        for(const FGameplayTag& gate : state.requiredGates){
            if(!state.openGates.HasTagExact(gate)){
                missing += gate.ToString() + TEXT(" ");
            }
        }
        UE_LOG(LogAwakenLoading, Log, TEXT("Status: %s, screen %s, %.2f s, closed: %s"), *state.reason.ToString(), *state.screenId.ToString(), FPlatformTime::Seconds() - state.startTime, *missing);
    }

    FAutoConsoleCommandWithWorldAndArgs cmdLoadingShow(TEXT("Awaken.Loading.Show"), TEXT("<reason>: show the loading cover"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&devShowLoadingCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdLoadingOpenGate(TEXT("Awaken.Loading.OpenGate"), TEXT("<gate>: open one gate"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&devOpenLoadingGateCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdLoadingFail(TEXT("Awaken.Loading.Fail"), TEXT("<failReason>: fail the current load"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&devFailLoadingCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdLoadingChoose(TEXT("Awaken.Loading.Choose"), TEXT("<TryAgain|ReturnToMainMenu>: press a failure button"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&devChooseLoadingCommand));
    FAutoConsoleCommandWithWorldAndArgs cmdLoadingStatus(TEXT("Awaken.Loading.Status"), TEXT("print the loading state to the log"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&devLoadingStatusCommand));

}

#endif
