// Public/SurvivalTickFramework/USurvivalSettings.h
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "USurvivalSettings.generated.h"

class UDA_SurvivalMeterDefinition;
class UDA_SurvivalTuning;

// Project Settings -> Game -> Awaken Survival. Points at the data of Doc B03 (Doc00 2.7: numbers are data).
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Survival"))
class THEAWAKEN_API USurvivalSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    USurvivalSettings();

    static const USurvivalSettings* get(){
        return GetDefault<USurvivalSettings>();
    }

    // One definition per meter: Hunger, Thirst, Fatigue, Illness.
    UPROPERTY(Config, EditAnywhere, Category = "Data")
    TArray<TSoftObjectPtr<UDA_SurvivalMeterDefinition>> meterDefinitions;

    UPROPERTY(Config, EditAnywhere, Category = "Data")
    TSoftObjectPtr<UDA_SurvivalTuning> tuning;
};
