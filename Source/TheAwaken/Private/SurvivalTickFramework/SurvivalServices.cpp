#include "SurvivalTickFramework/SurvivalServices.h"
#include "SurvivalTickFramework/SurvivalMeterComponent.h"
#include "SurvivalTickFramework/SurvivalLog.h"
#include "SurvivalTickFramework/USurvivalSettings.h"
#include "SurvivalTickFramework/DA_SurvivalMeterDefinition.h"
#include "SurvivalTickFramework/DA_SurvivalTuning.h"
#include "SurvivalTickFramework/02Tags/T_SurvivalTickFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"

void USurvivalServices::Initialize(FSubsystemCollectionBase& Collection){
    Super::Initialize(Collection);
    // R01's services must exist first: its Initialize registers its own stubs, and this one replaces one of them.
    Collection.InitializeDependency<UInventoryServices>();

    loadData();

    UInventoryServices* registry = getRegistry();
    if(registry == nullptr){
        UE_LOG(LogAwakenSurvival, Error, TEXT("Survival Tick framework: UInventoryServices is missing"));
        return;
    }
    // Replace R01's UStubSurvivalService with the real implementation.
    registry->registerSeam(UBPI_SurvivalService::StaticClass(), this);
    UE_LOG(LogAwakenSurvival, Log, TEXT("Survival Tick framework started: %d meter definitions, tuning %s"), definitions.Num(), tuning != nullptr ? TEXT("loaded") : TEXT("MISSING"));
}

USurvivalServices* USurvivalServices::get(const UObject* worldContext){
    UGameInstance* gameInstance = UGameplayStatics::GetGameInstance(worldContext);
    return gameInstance != nullptr ? gameInstance->GetSubsystem<USurvivalServices>() : nullptr;
}

UInventoryServices* USurvivalServices::getRegistry() const{
    const UGameInstance* gameInstance = GetGameInstance();
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UInventoryServices>() : nullptr;
}

void USurvivalServices::loadData(){
    definitions.Reset();
    tuning = nullptr;
    const USurvivalSettings* settings = USurvivalSettings::get();
    if(settings == nullptr){
        return;
    }
    tuning = settings->tuning.LoadSynchronous();
    if(tuning == nullptr){
        UE_LOG(LogAwakenSurvival, Error, TEXT("Survival Tick framework: no tuning asset. Set it in Project Settings -> Game -> Awaken Survival"));
    }
    for(const TSoftObjectPtr<UDA_SurvivalMeterDefinition>& soft : settings->meterDefinitions){
        UDA_SurvivalMeterDefinition* definition = soft.LoadSynchronous();
        if(definition == nullptr){
            continue;
        }
        FString problem;
        if(!definition->isDefinitionValid(problem)){
            UE_LOG(LogAwakenSurvival, Error, TEXT("Survival Tick framework: definition %s is skipped: %s"), *GetNameSafe(definition), *problem);
            continue;
        }
        if(findDefinition(definition->meterType) != nullptr){
            UE_LOG(LogAwakenSurvival, Warning, TEXT("Survival Tick framework: two definitions for the same meter type, %s is skipped"), *GetNameSafe(definition));
            continue;
        }
        definitions.Add(definition);
    }
}

bool USurvivalServices::isReady() const{
    return tuning != nullptr && definitions.Num() > 0;
}

const UDA_SurvivalMeterDefinition* USurvivalServices::findDefinition(E_SurvivalMeterType meterType) const{
    for(const UDA_SurvivalMeterDefinition* definition : definitions){
        if(definition != nullptr && definition->meterType == meterType){
            return definition;
        }
    }
    return nullptr;
}

bool USurvivalServices::isMeterActive(E_SurvivalMeterType meterType) const{
    const UDifficultySubsystem* difficulty = UDifficultySubsystem::get(this);
    return difficulty == nullptr || difficulty->isMeterActive(meterTagFor(meterType));
}

FGameplayTag USurvivalServices::meterTagFor(E_SurvivalMeterType meterType){
    switch(meterType){
        case E_SurvivalMeterType::Hunger:
            return T_Survival_Meter_Hunger.GetTag();
        case E_SurvivalMeterType::Thirst:
            return T_Survival_Meter_Thirst.GetTag();
        case E_SurvivalMeterType::Fatigue:
            return T_Survival_Meter_Fatigue.GetTag();
        default:
            return T_Survival_Meter_Illness.GetTag();
    }
}

bool USurvivalServices::meterTypeFromTag(const FGameplayTag& meterTag, E_SurvivalMeterType& outType){
    if(meterTag == T_Survival_Meter_Hunger.GetTag()){
        outType = E_SurvivalMeterType::Hunger;
    }else if(meterTag == T_Survival_Meter_Thirst.GetTag()){
        outType = E_SurvivalMeterType::Thirst;
    }else if(meterTag == T_Survival_Meter_Fatigue.GetTag()){
        outType = E_SurvivalMeterType::Fatigue;
    }else if(meterTag == T_Survival_Meter_Illness.GetTag()){
        outType = E_SurvivalMeterType::Illness;
    }else{
        return false;
    }
    return true;
}

USurvivalMeterComponent* USurvivalServices::findComponent(APlayerState* player){
    return player != nullptr ? player->FindComponentByClass<USurvivalMeterComponent>() : nullptr;
}

void USurvivalServices::modifyMeter_Implementation(APlayerState* player, FGameplayTag meterTag, float delta, FGameplayTag sourceTag){
    E_SurvivalMeterType meterType = E_SurvivalMeterType::Hunger;
    if(!meterTypeFromTag(meterTag, meterType)){
        UE_LOG(LogAwakenSurvival, Warning, TEXT("modifyMeter: %s is not a Survival.Meter tag, ignored"), *meterTag.ToString());
        return;
    }
    USurvivalMeterComponent* component = findComponent(player);
    if(component != nullptr){
        component->modifyMeter(meterType, delta, sourceTag);
    }
}

void USurvivalServices::registerIllnessSource_Implementation(APlayerState* player, FGameplayTag sourceTag, float durationHours){
    USurvivalMeterComponent* component = findComponent(player);
    if(component == nullptr || tuning == nullptr){
        return;
    }
    // Doc R01 passes only the duration (SourceDuration on the item). The rate belongs to the source and is data of this framework.
    const float rate = tuning->getSourceRate(sourceTag);
    if(rate <= 0.0f){
        UE_LOG(LogAwakenSurvival, Warning, TEXT("registerIllnessSource: no rate for %s in the tuning asset, ignored"), *sourceTag.ToString());
        return;
    }
    component->registerIllnessSource(sourceTag, rate, durationHours);
}

bool USurvivalServices::isIllnessActive_Implementation(APlayerState* player){
    return isMeterActive(E_SurvivalMeterType::Illness);
}
