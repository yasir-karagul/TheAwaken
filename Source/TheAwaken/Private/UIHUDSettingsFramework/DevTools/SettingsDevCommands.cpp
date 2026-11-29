#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "UIHUDSettingsFramework/AwakenGameUserSettings.h"
#include "UIHUDSettingsFramework/DA_SettingsConfig.h"
#include "UIHUDSettingsFramework/AwakenUILog.h"
#include "UIHUDSettingsFramework/AwakenUISettings.h"
#include "UIHUDSettingsFramework/01Structs/S_UIHUDSettingsFramework.h"
#include "UIHUDSettingsFramework/02Tags/T_UIHUDSettingsFramework.h"

// Local commands of the settings framework (Step 14.2). Each writes one line to LogAwakenUI. None writes a
// save slot; the ones that change a setting write only the local settings file, as the panel would.

static int32 devNextRequestId = 9000;
static int32 devRiskyRequestId = -1;
static int32 devConfirmRequestId = -1;
static FGameplayMessageListenerHandle devAnswerHandle;

static UGameplayMessageSubsystem* findRouter(UWorld* world){
    UGameInstance* gameInstance = (world != nullptr) ? world->GetGameInstance() : nullptr;
    return (gameInstance != nullptr) ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
}

// Listens once for UI.Confirm.Answered and acts like the Options panel would (Step 13.7): button 0 keeps a
// pending risky change; button 1, a timeout or any other answer discards it.
static void ensureAnswerListener(UGameplayMessageSubsystem* router){
    if(devAnswerHandle.IsValid()){
        return;
    }
    devAnswerHandle = router->RegisterListener<FS_UIConfirmAnsweredMessage>(T_UI_Confirm_Answered,
        [](FGameplayTag channel, const FS_UIConfirmAnsweredMessage& message){
            UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
            if(message.requestId == devRiskyRequestId && settings != nullptr){
                const bool keep = (message.buttonIndex == 0) && !message.timedOut;
                if(keep){
                    settings->keepRiskyChange();
                }else{
                    settings->discardRiskyChange();
                }
                UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.Settings.Risky answered: button %d, timed out %d -> %s"), *getUIRoleName(nullptr), message.buttonIndex, message.timedOut ? 1 : 0, keep ? TEXT("kept") : TEXT("discarded"));
                devRiskyRequestId = -1;
            }else if(message.requestId == devConfirmRequestId){
                UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.Settings.Confirm answered: button %d, timed out %d"), *getUIRoleName(nullptr), message.buttonIndex, message.timedOut ? 1 : 0);
                devConfirmRequestId = -1;
            }
        });
}

static void raiseConfirm(UGameplayMessageSubsystem* router, int32 requestId, float timeoutSeconds){
    FS_UIShowConfirmMessage message;
    message.requestId = requestId;
    message.messageKey = FName("UI.Settings.Confirm.KeepChanges");
    message.buttonKeys.Add(FName("UI.Settings.Confirm.Keep"));
    message.buttonKeys.Add(FName("UI.Settings.Confirm.Discard"));
    message.timeoutSeconds = timeoutSeconds;
    message.defaultButtonIndex = 1;     // Discard: the safe button the timeout presses
    router->BroadcastMessage(T_UI_Request_ShowConfirm, message);
}

static void runDump(const TArray<FString>& args, UWorld* world){
    UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    if(settings == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.Settings.Dump: the Game User Settings Class is not AwakenGameUserSettings"), *getUIRoleName(world));
        return;
    }
    const int32 optionCount = static_cast<int32>(E_SettingsOption::Count);
    for(int32 index = 0; index < optionCount; index++){
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] Settings option %d = %d"), *getUIRoleName(world), index, settings->getOptionsValue(static_cast<E_SettingsOption>(index)));
    }
    const int32 valueCount = static_cast<int32>(E_SettingsValue::Count);
    for(int32 index = 0; index < valueCount; index++){
        UE_LOG(LogAwakenUI, Log, TEXT("[%s] Settings value %d = %f"), *getUIRoleName(world), index, settings->getValue(static_cast<E_SettingsValue>(index)));
    }
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Settings benchmark tier %d, attempts %d, pending risky change %d"), *getUIRoleName(world), settings->getBenchmarkTier(), settings->getBenchmarkAttempts(), static_cast<int32>(settings->getPendingRiskyKind()));
}

static void runPreset(const TArray<FString>& args, UWorld* world){
    UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    if(settings == nullptr || args.Num() < 1){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.Settings.Preset <0-3>: no settings object or no tier"), *getUIRoleName(world));
        return;
    }
    const int32 tier = FMath::Clamp(FCString::Atoi(*args[0]), 0, 3);
    settings->applyPreset(tier);
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.Settings.Preset %d applied, overall now %d"), *getUIRoleName(world), tier, settings->getOptionsValue(E_SettingsOption::Overall));
}

// Awaken.Settings.Risky <ScreenMode|Resolution|Monitor|Hdr> <value>
static void runRisky(const TArray<FString>& args, UWorld* world){
    UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    UGameplayMessageSubsystem* router = findRouter(world);
    if(settings == nullptr || router == nullptr || args.Num() < 2){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.Settings.Risky <ScreenMode|Resolution|Monitor|Hdr> <value>: missing object or argument"), *getUIRoleName(world));
        return;
    }
    E_RiskyChange kind = E_RiskyChange::None;
    if(args[0] == TEXT("ScreenMode")){
        kind = E_RiskyChange::ScreenMode;
    }else if(args[0] == TEXT("Resolution")){
        kind = E_RiskyChange::Resolution;
    }else if(args[0] == TEXT("Monitor")){
        kind = E_RiskyChange::Monitor;
    }else if(args[0] == TEXT("Hdr")){
        kind = E_RiskyChange::Hdr;
    }else{
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.Settings.Risky: unknown row %s"), *getUIRoleName(world), *args[0]);
        return;
    }

    const UDA_SettingsConfig* config = GetDefault<UAwakenUISettings>()->settingsConfig.LoadSynchronous();
    const float timeout = (config != nullptr) ? static_cast<float>(config->confirmTimeoutSeconds) : 10.0f;

    ensureAnswerListener(router);
    settings->beginRiskyChange(kind, FCString::Atoi(*args[1]));
    devRiskyRequestId = devNextRequestId++;
    raiseConfirm(router, devRiskyRequestId, timeout);
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.Settings.Risky %s %s: confirm %d raised, timeout %f"), *getUIRoleName(world), *args[0], *args[1], devRiskyRequestId, timeout);
}

// Awaken.Settings.Confirm <timeoutSeconds>: two test buttons; the answer is printed when it arrives.
static void runConfirm(const TArray<FString>& args, UWorld* world){
    UGameplayMessageSubsystem* router = findRouter(world);
    if(router == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.Settings.Confirm: no message router"), *getUIRoleName(world));
        return;
    }
    const float timeout = (args.Num() > 0) ? FCString::Atof(*args[0]) : 0.0f;
    ensureAnswerListener(router);
    devConfirmRequestId = devNextRequestId++;
    raiseConfirm(router, devConfirmRequestId, timeout);
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.Settings.Confirm: request %d raised, timeout %f"), *getUIRoleName(world), devConfirmRequestId, timeout);
}

static void runResetBenchmark(const TArray<FString>& args, UWorld* world){
    UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    if(settings == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Awaken.Settings.ResetBenchmark: no settings object"), *getUIRoleName(world));
        return;
    }
    settings->resetBenchmarkState();
    UE_LOG(LogAwakenUI, Log, TEXT("[%s] Awaken.Settings.ResetBenchmark: tier %d, attempts %d"), *getUIRoleName(world), settings->getBenchmarkTier(), settings->getBenchmarkAttempts());
}

static FAutoConsoleCommandWithWorldAndArgs settings_dumpCommand(   // prefixed: Stats also has a file-scope dumpCommand (unity build)
    TEXT("Awaken.Settings.Dump"),
    TEXT("Prints every option value, number value, the benchmark tier and attempts, and the pending risky change."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runDump));

static FAutoConsoleCommandWithWorldAndArgs presetCommand(
    TEXT("Awaken.Settings.Preset"),
    TEXT("Applies a graphics preset tier: 0 Low, 1 Medium, 2 High, 3 Ultra."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runPreset));

static FAutoConsoleCommandWithWorldAndArgs riskyCommand(
    TEXT("Awaken.Settings.Risky"),
    TEXT("Starts a risky change and raises the Keep or Discard dialog: ScreenMode|Resolution|Monitor|Hdr <value>."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runRisky));

static FAutoConsoleCommandWithWorldAndArgs confirmCommand(
    TEXT("Awaken.Settings.Confirm"),
    TEXT("Raises the generic confirm dialog with two test buttons: <timeoutSeconds>."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runConfirm));

static FAutoConsoleCommandWithWorldAndArgs resetBenchmarkCommand(
    TEXT("Awaken.Settings.ResetBenchmark"),
    TEXT("Benchmark tier back to -1 and attempts to 0, so the first-launch run can be repeated."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&runResetBenchmark));

#endif
