#include "UIHUDSettingsFramework/AudioOutputDeviceSubsystem.h"
#include "UIHUDSettingsFramework/AwakenGameUserSettings.h"
#include "UIHUDSettingsFramework/AwakenUILog.h"
#include "AudioDeviceNotificationSubsystem.h"
#include "Engine/Engine.h"

// Engine subsystem access. The guide wrote UAudioDeviceNotificationSubsystem::Get(); an engine
// subsystem is reached through GEngine in every 5.x version, so this file uses that (F.1).
static UAudioDeviceNotificationSubsystem* findNotificationSubsystem(){
    return (GEngine != nullptr) ? GEngine->GetEngineSubsystem<UAudioDeviceNotificationSubsystem>() : nullptr;
}

void UAudioOutputDeviceSubsystem::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);
    // Follow the system default from the start (the proven AutoSwapOutputDevice).
    UAudioDeviceNotificationSubsystem* notifications = findNotificationSubsystem();
    if(notifications != nullptr){
        notifications->DefaultRenderDeviceChanged.AddDynamic(this, &UAudioOutputDeviceSubsystem::onDefaultDeviceChanged);
    }else{
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Audio: the device notification subsystem was not found; the default device will not be followed"), *getUIRoleName(nullptr));
    }
    FOnAudioOutputDevicesObtained callback;
    callback.BindDynamic(this, &UAudioOutputDeviceSubsystem::onGotDevices);
    requestOutputDevices(callback);
}

void UAudioOutputDeviceSubsystem::Deinitialize(){
    UAudioDeviceNotificationSubsystem* notifications = findNotificationSubsystem();
    if(notifications != nullptr){
        notifications->DefaultRenderDeviceChanged.RemoveDynamic(this, &UAudioOutputDeviceSubsystem::onDefaultDeviceChanged);
    }
    Super::Deinitialize();
}

void UAudioOutputDeviceSubsystem::requestOutputDevices(const FOnAudioOutputDevicesObtained& callback){
    UAudioMixerBlueprintLibrary::GetAvailableAudioOutputDevices(GetGameInstance(), callback);
}

void UAudioOutputDeviceSubsystem::swapOutputDevice(const FString& deviceId){
    FOnCompletedDeviceSwap done;
    done.BindDynamic(this, &UAudioOutputDeviceSubsystem::onSwapCompleted);
    UAudioMixerBlueprintLibrary::SwapAudioOutputDevice(GetGameInstance(), deviceId, done);
}

// Startup device list: the stored device when it is present,
// else the system default (the first device with the system-default flag).
void UAudioOutputDeviceSubsystem::onGotDevices(const TArray<FAudioOutputDeviceInfo>& devices){
    const UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    const FString stored = (settings != nullptr) ? settings->getOutputDeviceId() : FString();
    for(int32 index = 0; index < devices.Num() && !stored.IsEmpty(); index++){
        if(devices[index].DeviceId == stored){
            swapOutputDevice(stored);   // AWAKEN: the player's own choice wins
            return;
        }
    }
    for(int32 index = 0; index < devices.Num(); index++){
        if(devices[index].bIsSystemDefault){
            swapOutputDevice(devices[index].DeviceId);
            return;                      // the loop breaks at the first system default
        }
    }
}

// The system default changed. AWAKEN: a player who chose a device
// keeps it; only a player on "System default" (empty id) follows the system.
void UAudioOutputDeviceSubsystem::onDefaultDeviceChanged(EAudioDeviceChangedRole role, FString deviceId){
    const UAwakenGameUserSettings* settings = UAwakenGameUserSettings::get();
    if(settings != nullptr && !settings->getOutputDeviceId().IsEmpty()){
        return;
    }
    swapOutputDevice(deviceId);
}

void UAudioOutputDeviceSubsystem::onSwapCompleted(const FSwapAudioOutputResult& result){
    if(result.Result == ESwapAudioOutputDeviceResultState::Failure){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Audio: the output device swap failed"), *getUIRoleName(nullptr));
        return;
    }
    onOutputDeviceSwapped.Broadcast();
}
