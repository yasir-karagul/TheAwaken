#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "AudioMixerBlueprintLibrary.h"
#include "UIHUDSettingsFramework/04Delegates/D_UIHUDSettingsFramework.h"
#include "AudioOutputDeviceSubsystem.generated.h"

// The output-device logic of the proven Blueprint, ported into one game-instance subsystem (D-36).
// The delegate types and names are the audio mixer module's; confirm them against the 5.8 headers (F.1).
// R09 may take this class over unchanged (a change report to the Doc R09 owner).
UCLASS()
class THEAWAKEN_API UAudioOutputDeviceSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

    // Asynchronous. The panel binds a callback to the result (the device list).
    void requestOutputDevices(const FOnAudioOutputDevicesObtained& callback);

    // Swaps to a device, or to the system default when the id is empty or not found.
    UFUNCTION(BlueprintCallable, Category="Audio")
    void swapOutputDevice(const FString& deviceId);

    // Raised when a swap succeeded (the panel refreshes its list and the current device).
    UPROPERTY(BlueprintAssignable)
    FD_OutputDeviceSwapped onOutputDeviceSwapped;

private:
    UFUNCTION()
    void onGotDevices(const TArray<FAudioOutputDeviceInfo>& devices);

    UFUNCTION()
    void onDefaultDeviceChanged(EAudioDeviceChangedRole role, FString deviceId);

    UFUNCTION()
    void onSwapCompleted(const FSwapAudioOutputResult& result);
};
