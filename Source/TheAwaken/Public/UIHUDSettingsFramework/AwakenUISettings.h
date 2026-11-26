#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "AwakenUISettings.generated.h"

class UDA_UIConfig;
class UDA_UIScreenRegistry;
class UDA_SettingsConfig;

// Project Settings > Awaken > UI (GUIDE CHOICE, D-2). One page serves the UI and the settings framework.
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="UI"))
class THEAWAKEN_API UAwakenUISettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Config, Category="UI")
    TSoftObjectPtr<UDA_UIConfig> config;

    UPROPERTY(EditAnywhere, Config, Category="UI")
    TSoftObjectPtr<UDA_UIScreenRegistry> screenRegistry;

    // The data asset of the settings framework (presets, value ranges, grade material).
    UPROPERTY(EditAnywhere, Config, Category="UI")
    TSoftObjectPtr<UDA_SettingsConfig> settingsConfig;

    virtual FName GetCategoryName() const override;
};
