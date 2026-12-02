#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UProcessingSettings.generated.h"

// Project Settings -> Game -> Awaken Processing. Every value is tuning data (Doc00 2.7). Per recipe values are on the
// recipe, per station values on UProcessingComponent.
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Processing"))
class THEAWAKEN_API UProcessingSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UProcessingSettings();

    static const UProcessingSettings* get(){
        return GetDefault<UProcessingSettings>();
    }

    // Doc02 19.6: host eye to the station for an insert or a collect request. Inclusive. B18 checks its own range for a press.
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "50")) float useRange = 350.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Requests", meta = (ClampMin = "0")) float rangeSlack = 50.0f;

    // 3.5 (A95, A96 q141, A106 S3-F03): extra growing days per rain hour. 0 in version one, and not wired: Doc B14 keeps no
    // daily rain total yet (PD14). Kept here so turning it on is data.
    UPROPERTY(Config, EditAnywhere, Category = "Crops", meta = (ClampMin = "0")) float rainGrowthBonusPerHour = 0.0f;
    // Only for the finish-time ESTIMATE of a crop (the UI). Growth itself counts rollovers (S3-F22).
    UPROPERTY(Config, EditAnywhere, Category = "Crops", meta = (ClampMin = "1")) int32 gameSecondsPerDay = 86400;
};
