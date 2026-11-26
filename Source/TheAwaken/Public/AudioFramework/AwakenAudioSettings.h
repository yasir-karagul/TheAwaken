#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "AwakenAudioSettings.generated.h"

class UDA_AudioTuning;

// Project Settings > Game > Awaken Audio. Names the one tuning asset (Step 5), the same pattern as UCombatSettings.
UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Awaken Audio"))
class THEAWAKEN_API UAwakenAudioSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UAwakenAudioSettings();

    UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category="Audio")
    TSoftObjectPtr<UDA_AudioTuning> tuning;

    static const UAwakenAudioSettings* get();
};
