#include "DevToolsTestingFramework/AwakenDevSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

UAwakenDevSubsystem* UAwakenDevSubsystem::get(const UObject* worldContext){
    UGameInstance* gameInstance = worldContext != nullptr ? UGameplayStatics::GetGameInstance(worldContext) : nullptr;
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UAwakenDevSubsystem>() : nullptr;
}

bool UAwakenDevSubsystem::applyNetProfile(UWorld* world, FName profileName, const FS_DevNetProfile& values){
#if DO_ENABLE_NET_TEST
    if(world == nullptr){
        return false;
    }
    FPacketSimulationSettings settings;
    settings.PktLag = values.lagMs;
    settings.PktLagVariance = values.lagVarianceMs;
    settings.PktLoss = values.lossPercent;
    settings.PktOrder = values.orderPercent;
    settings.PktDup = values.dupPercent;
    int32 drivers = 0;
    const FWorldContext* worldContext = GEngine != nullptr ? GEngine->GetWorldContextFromWorld(world) : nullptr;
    if(worldContext != nullptr){
        for(const FNamedNetDriver& named : worldContext->ActiveNetDrivers){
            if(named.NetDriver != nullptr){
                named.NetDriver->SetPacketSimulationSettings(settings);
                drivers++;
            }
        }
    }
    activeNetProfile = profileName;
    activeNetValues = values;
    UE_LOG(LogTemp, Log, TEXT("[Dev] Awaken.Net.Emulate: %s on this machine (%d net driver(s)): lag %d ms +/- %d, loss %d%%, order %d%%, dup %d%%"),
        *profileName.ToString(), drivers, values.lagMs, values.lagVarianceMs, values.lossPercent, values.orderPercent, values.dupPercent);
    return true;
#else
    return false;
#endif
}

bool UAwakenDevSubsystem::parseNetArguments(const TArray<FString>& arguments, const UDataTable* table, FName& outName, FS_DevNetProfile& outValues, FString& outProblem){
    outValues = FS_DevNetProfile();
    if(arguments.IsEmpty()){
        outProblem = TEXT("give a profile (Off, a DT_DevNetProfiles row) or values: lag= variance= loss= order= dup=");
        return false;
    }
    if(arguments.Num() == 1 && !arguments[0].Contains(TEXT("="))){
        const FName name(*arguments[0]);
        if(arguments[0].Equals(TEXT("Off"), ESearchCase::IgnoreCase)){
            outName = TEXT("Off");
            return true;
        }
        const FS_DevNetProfile* row = table != nullptr ? table->FindRow<FS_DevNetProfile>(name, TEXT("Awaken.Net.Emulate"), false) : nullptr;
        if(row == nullptr){
            outProblem = table != nullptr ? FString::Printf(TEXT("no row %s in DT_DevNetProfiles"), *arguments[0])
                                          : TEXT("DT_DevNetProfiles is not set (Project Settings -> Awaken Dev Tools); give values instead");
            return false;
        }
        outName = name;
        outValues = *row;
        return true;
    }
    outName = TEXT("Custom");
    for(const FString& argument : arguments){
        FString key;
        FString value;
        if(!argument.Split(TEXT("="), &key, &value) || !value.IsNumeric()){
            outProblem = FString::Printf(TEXT("cannot read '%s' (expected key=number)"), *argument);
            return false;
        }
        const int32 number = FMath::Max(0, FCString::Atoi(*value));
        if(key.Equals(TEXT("lag"), ESearchCase::IgnoreCase)){
            outValues.lagMs = number;
        }else if(key.Equals(TEXT("variance"), ESearchCase::IgnoreCase)){
            outValues.lagVarianceMs = number;
        }else if(key.Equals(TEXT("loss"), ESearchCase::IgnoreCase)){
            outValues.lossPercent = FMath::Min(number, 100);
        }else if(key.Equals(TEXT("order"), ESearchCase::IgnoreCase)){
            outValues.orderPercent = FMath::Min(number, 100);
        }else if(key.Equals(TEXT("dup"), ESearchCase::IgnoreCase)){
            outValues.dupPercent = FMath::Min(number, 100);
        }else{
            outProblem = FString::Printf(TEXT("unknown key '%s' (lag, variance, loss, order, dup)"), *key);
            return false;
        }
    }
    return true;
}
