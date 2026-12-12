// Doc B22: the dev tools' per-game-instance state. K62: the active network emulation profile (B22 guide 7.3).
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Engine/DeveloperSettings.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "AwakenDevSubsystem.generated.h"

// One row of DT_DevNetProfiles (Good, Typical, Bad). The numbers are data the team chooses (B22 9).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_DevNetProfile : public FTableRowBase{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", Units = "ms")) int32 lagMs = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", Units = "ms")) int32 lagVarianceMs = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", ClampMax = "100")) int32 lossPercent = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", ClampMax = "100")) int32 orderPercent = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0", ClampMax = "100")) int32 dupPercent = 0;
};

// Project Settings -> Game -> Awaken Dev Tools. Non-shipping content only.
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Dev Tools"))
class THEAWAKEN_API UAwakenDevSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    static const UAwakenDevSettings* get(){
        return GetDefault<UAwakenDevSettings>();
    }

    // DT_DevNetProfiles (row struct FS_DevNetProfile). Empty: Awaken.Net.Emulate takes numbers only (lag=, loss=...).
    UPROPERTY(Config, EditAnywhere, Category = "Network", meta = (RequiredAssetDataTags = "RowStructure=/Script/TheAwaken.S_DevNetProfile"))
    TSoftObjectPtr<UDataTable> netProfiles;
};

UCLASS()
class THEAWAKEN_API UAwakenDevSubsystem : public UGameInstanceSubsystem{
    GENERATED_BODY()

public:
    static UAwakenDevSubsystem* get(const UObject* worldContext);

    // Awaken.Net.Emulate: profile name (a row, "Off", or "Custom"), and the values applied to this machine's net drivers.
    FName getActiveNetProfile() const{
        return activeNetProfile;
    }
    const FS_DevNetProfile& getActiveNetValues() const{
        return activeNetValues;
    }
    // Applies to every net driver of `world` (this machine only, B22 3.3 Local). False when the build has no packet simulation.
    bool applyNetProfile(UWorld* world, FName profileName, const FS_DevNetProfile& values);

    // Parses "Off", a profile row name, or key=value pairs (lag, variance, loss, order, dup). Pure: tests call it.
    static bool parseNetArguments(const TArray<FString>& arguments, const UDataTable* table, FName& outName, FS_DevNetProfile& outValues, FString& outProblem);

private:
    FName activeNetProfile = TEXT("Off");
    FS_DevNetProfile activeNetValues;
};
