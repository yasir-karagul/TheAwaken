#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "StatsFramework/StatsLibrary.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "GameFrameworkClassTable/AwakenPlayerState.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "SurvivalTickFramework/SurvivalLog.h"
#include "SurvivalTickFramework/SurvivalMeterComponent.h"
#include "SurvivalTickFramework/SurvivalServices.h"
#include "SurvivalTickFramework/02Tags/T_SurvivalTickFramework.h"

#if !UE_BUILD_SHIPPING

// Doc B22 3.2 and 3.10. Awaken.Player.SetMeter is listed under B22 with owners R08 and B03: the meter and blood part lives here.
// Every command takes an optional player=<index> and the mutating ones run on the host with a target (Doc B22 3.2).
namespace{
    AAwakenPlayerState* resolveSurvivalTarget(UWorld* world, const TArray<FString>& args){
        if(world == nullptr){
            return nullptr;
        }
        int32 playerIndex = 0;
        for(const FString& arg : args){
            FString value;
            if(arg.Split(TEXT("player="), nullptr, &value)){
                playerIndex = FCString::Atoi(*value);
            }
        }
        APlayerController* controller = UGameplayStatics::GetPlayerController(world, playerIndex);
        return controller != nullptr ? controller->GetPlayerState<AAwakenPlayerState>() : nullptr;
    }

    // The arguments that are not player=<index>, in order.
    TArray<FString> survivalPositionalArgs(const TArray<FString>& args){
        TArray<FString> result;
        for(const FString& arg : args){
            if(!arg.Contains(TEXT("="))){
                result.Add(arg);
            }
        }
        return result;
    }

    USurvivalMeterComponent* findSurvivalMeters(UWorld* world, const TArray<FString>& args, bool requireHost, const TCHAR* commandName){
        AAwakenPlayerState* playerState = resolveSurvivalTarget(world, args);
        if(playerState == nullptr || (requireHost && world->GetNetMode() == NM_Client)){
            UE_LOG(LogAwakenSurvival, Warning, TEXT("%s %s"), commandName, requireHost ? TEXT("runs on the host with a target") : TEXT("needs a target player"));
            return nullptr;
        }
        return playerState->FindComponentByClass<USurvivalMeterComponent>();
    }

    bool survivalMeterFromName(const FString& name, E_SurvivalMeterType& outType){
        if(name.Equals(TEXT("hunger"), ESearchCase::IgnoreCase)){
            outType = E_SurvivalMeterType::Hunger;
        }else if(name.Equals(TEXT("thirst"), ESearchCase::IgnoreCase)){
            outType = E_SurvivalMeterType::Thirst;
        }else if(name.Equals(TEXT("fatigue"), ESearchCase::IgnoreCase)){
            outType = E_SurvivalMeterType::Fatigue;
        }else if(name.Equals(TEXT("illness"), ESearchCase::IgnoreCase)){
            outType = E_SurvivalMeterType::Illness;
        }else{
            return false;
        }
        return true;
    }

    FGameplayTag survivalSourceFromName(const FString& name){
        if(name.Equals(TEXT("UntreatedWater"), ESearchCase::IgnoreCase)){
            return T_Survival_IllnessSource_UntreatedWater.GetTag();
        }
        if(name.Equals(TEXT("SpoiledFood"), ESearchCase::IgnoreCase)){
            return T_Survival_IllnessSource_SpoiledFood.GetTag();
        }
        if(name.Equals(TEXT("RawMeat"), ESearchCase::IgnoreCase)){
            return T_Survival_IllnessSource_RawMeat.GetTag();
        }
        if(name.Equals(TEXT("Blood"), ESearchCase::IgnoreCase)){
            return T_Survival_IllnessSource_Blood.GetTag();
        }
        return FGameplayTag();
    }
}

static FAutoConsoleCommandWithWorldAndArgs survival_setMeterCommand(TEXT("Awaken.Player.SetMeter"), TEXT("Awaken.Player.SetMeter <hunger|thirst|fatigue|illness|blood|health> <value> [player=<index>]. Host only. Sets the value without the rules of the meter."), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
    const TArray<FString> words = survivalPositionalArgs(args);
    AAwakenPlayerState* playerState = resolveSurvivalTarget(world, args);
    if(playerState == nullptr || world->GetNetMode() == NM_Client || words.Num() < 2){
        UE_LOG(LogAwakenSurvival, Warning, TEXT("Awaken.Player.SetMeter <name> <value> [player=<index>] runs on the host with a target"));
        return;
    }
    USurvivalMeterComponent* meters = playerState->FindComponentByClass<USurvivalMeterComponent>();
    const float value = FCString::Atof(*words[1]);
    E_SurvivalMeterType meterType = E_SurvivalMeterType::Hunger;
    if(words[0].Equals(TEXT("health"), ESearchCase::IgnoreCase)){
        // The health part belongs to Doc R08: go through its own function, as a delta to the wanted value.
        const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(playerState);
        if(vitals != nullptr){
            UStatsLibrary::modifyHP(playerState, value - vitals->getCurrentHP(), FGameplayTag(), nullptr);
        }
    }else if(meters == nullptr){
        UE_LOG(LogAwakenSurvival, Warning, TEXT("Awaken.Player.SetMeter: the player has no survival component"));
    }else if(words[0].Equals(TEXT("blood"), ESearchCase::IgnoreCase)){
        meters->setBloodAmount(value);
    }else if(survivalMeterFromName(words[0], meterType)){
        meters->setMeterValue(meterType, value, FGameplayTag());
    }else{
        UE_LOG(LogAwakenSurvival, Warning, TEXT("Awaken.Player.SetMeter: %s is not hunger, thirst, fatigue, illness, blood or health"), *words[0]);
        return;
    }
    if(meters != nullptr){
        UE_LOG(LogAwakenSurvival, Log, TEXT("[%s][%s] SetMeter done: %s"), *UStatsLibrary::getRoleName(world), *UStatsLibrary::getPlayerId(playerState), *meters->describe());
    }
}));

static FAutoConsoleCommandWithWorldAndArgs survival_dumpCommand(TEXT("Awaken.Survival.Dump"), TEXT("Awaken.Survival.Dump [player=<index>]. Local. Prints the meters, tiers, blood and (on the host) the illness sources."), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
    AAwakenPlayerState* playerState = resolveSurvivalTarget(world, args);
    USurvivalMeterComponent* meters = playerState != nullptr ? playerState->FindComponentByClass<USurvivalMeterComponent>() : nullptr;
    if(meters == nullptr){
        return;
    }
    UE_LOG(LogAwakenSurvival, Log, TEXT("[%s][%s] %s"), *UStatsLibrary::getRoleName(world), *UStatsLibrary::getPlayerId(playerState), *meters->describe());
}));

static FAutoConsoleCommandWithWorldAndArgs survival_stepCommand(TEXT("Awaken.Survival.Step"), TEXT("Awaken.Survival.Step <gameHours> [player=<index>]. Host only. Runs the meters for that many in-game hours at once."), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
    const TArray<FString> words = survivalPositionalArgs(args);
    USurvivalMeterComponent* meters = findSurvivalMeters(world, args, true, TEXT("Awaken.Survival.Step"));
    if(meters != nullptr && words.Num() >= 1){
        meters->devAdvanceGameHours(FCString::Atof(*words[0]));
    }
}));

static FAutoConsoleCommandWithWorldAndArgs survival_illnessCommand(TEXT("Awaken.Survival.Illness"), TEXT("Awaken.Survival.Illness <add|remove> <UntreatedWater|SpoiledFood|RawMeat|Blood> [hours] [player=<index>]. Host only. Rates come from the tuning asset."), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
    const TArray<FString> words = survivalPositionalArgs(args);
    USurvivalMeterComponent* meters = findSurvivalMeters(world, args, true, TEXT("Awaken.Survival.Illness"));
    if(meters == nullptr || words.Num() < 2){
        return;
    }
    const FGameplayTag sourceTag = survivalSourceFromName(words[1]);
    if(!sourceTag.IsValid()){
        UE_LOG(LogAwakenSurvival, Warning, TEXT("Awaken.Survival.Illness: %s is not a source name"), *words[1]);
        return;
    }
    if(words[0].Equals(TEXT("remove"), ESearchCase::IgnoreCase)){
        meters->unregisterIllnessSource(sourceTag);
    }else{
        const float hours = words.Num() >= 3 ? FCString::Atof(*words[2]) : 6.0f;
        // Through the same door Item uses, so the rate is read from the tuning asset exactly like in play.
        USurvivalServices* services = USurvivalServices::get(world);
        AAwakenPlayerState* playerState = resolveSurvivalTarget(world, args);
        if(services != nullptr){
            services->registerIllnessSource_Implementation(playerState, sourceTag, hours);
        }
    }
}));

static FAutoConsoleCommandWithWorldAndArgs survival_sleepCommand(TEXT("Awaken.Survival.Sleep"), TEXT("Awaken.Survival.Sleep [player=<index>]. Host only. Runs what a group sleep does to the player: the Hunger and Thirst cost, the Fatigue reset and the wake regeneration."), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
    USurvivalMeterComponent* meters = findSurvivalMeters(world, args, true, TEXT("Awaken.Survival.Sleep"));
    if(meters != nullptr){
        meters->applySleepCost();
        meters->onSuccessfulSleep();
    }
}));

static FAutoConsoleCommandWithWorldAndArgs survival_starveCommand(TEXT("Awaken.Survival.Starve"), TEXT("Awaken.Survival.Starve [player=<index>]. Host only. Hunger and Thirst to 0: the situation most likely to break (health drain, the worst tier, death)."), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& args, UWorld* world){
    USurvivalMeterComponent* meters = findSurvivalMeters(world, args, true, TEXT("Awaken.Survival.Starve"));
    if(meters != nullptr){
        meters->setMeterValue(E_SurvivalMeterType::Hunger, 0.0f, FGameplayTag());
        meters->setMeterValue(E_SurvivalMeterType::Thirst, 0.0f, FGameplayTag());
    }
}));

#endif
