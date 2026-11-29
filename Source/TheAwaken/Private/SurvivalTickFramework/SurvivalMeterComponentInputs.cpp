// The inputs of the meters: what other frameworks tell this one (time skips, blood, water) and what it reads from them (cold, rain).
#include "SurvivalTickFramework/SurvivalMeterComponent.h"
#include "SurvivalTickFramework/SurvivalServices.h"
#include "SurvivalTickFramework/SurvivalLog.h"
#include "SurvivalTickFramework/DA_SurvivalTuning.h"
#include "SurvivalTickFramework/02Tags/T_SurvivalTickFramework.h"
#include "TimeFramework/TimeSubsystem.h"
#include "TimeFramework/00Enums/E_TimeFramework.h"
#include "TimeFramework/01Structs/S_TimeFramework.h"
#include "TimeFramework/02Tags/T_TimeFramework.h"
#include "TimeFramework/03Interfaces/BPI_SleepEligibility.h"
#include "CombatFramework/CombatLibrary.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "WeatherFramework/WeatherSubsystem.h"
#include "WeatherFramework/ShelterComponent.h"
#include "WeatherFramework/01Structs/S_WeatherFramework.h"
#include "EquipmentFramework/UBFL_Equipment.h"
#include "GameFrameworkClassTable/AwakenCharacter.h"
#include "GameFramework/PlayerState.h"

// =====================================================================================================================
// Listeners (server only)
// =====================================================================================================================

void USurvivalMeterComponent::registerListeners(){
    UGameplayMessageSubsystem* messages = getMessages();
    if(messages == nullptr){
        return;
    }
    listenerHandles.Add(messages->RegisterListener<FS_TimeSkipAnnouncedMessage>(T_Time_SkipAnnounced.GetTag(), this, &USurvivalMeterComponent::onTimeSkipAnnounced));
    listenerHandles.Add(messages->RegisterListener<FS_BloodSplashedMessage>(T_Combat_BloodSplashed.GetTag(), this, &USurvivalMeterComponent::onBloodSplashed));
    listenerHandles.Add(messages->RegisterListener<FS_WaterEnteredMessage>(T_Water_Entered.GetTag(), this, &USurvivalMeterComponent::onWaterEntered));
    listenerHandles.Add(messages->RegisterListener<FS_WaterExitedMessage>(T_Water_Exited.GetTag(), this, &USurvivalMeterComponent::onWaterExited));
}

void USurvivalMeterComponent::unregisterListeners(){
    for(FGameplayMessageListenerHandle& handle : listenerHandles){
        handle.Unregister();
    }
    listenerHandles.Reset();
}

void USurvivalMeterComponent::onTimeSkipAnnounced(FGameplayTag channel, const FS_TimeSkipAnnouncedMessage& message){
    if(!isServer()){
        return;
    }
    UTimeSubsystem* time = UTimeSubsystem::get(this);
    APlayerState* playerState = getOwnerState();
    if(time == nullptr || playerState == nullptr){
        return;
    }
    if(time->isGroupSleepSkipRunning()){
        // Doc B03 3.2a and the Doc R12 3.7 reconciliation. The sleep cost replaces the meter ticks of the skipped hours (decision D6).
        // It reaches every player except Restrained and Arriving ones, also players who are Downed, Bagless or away.
        const E_SleepCountState state = IBPI_SleepEligibility::Execute_getSleepCountState(playerState);
        if(state != E_SleepCountState::Restrained && state != E_SleepCountState::Arriving){
            applySleepCost();
        }
        // The Fatigue reset and the wake regeneration only for a player who was registered when the skip fired (Doc R12 3.2).
        if(time->getSkipRegisteredPlayers().Contains(playerState)){
            onSuccessfulSleep();
        }
        UE_LOG(LogAwakenSurvival, Log, TEXT("%s group sleep skip handled (sleep state %s)"), *logTag(), *UEnum::GetValueAsString(state));
        return;
    }
    // Any other skip (the dev skip, for example): the meters catch up for the skipped game time.
    const float skippedHours = static_cast<float>(message.toGameTime - message.fromGameTime) / 3600.0f;
    if(skippedHours > 0.0f && !isFrozen()){
        UE_LOG(LogAwakenSurvival, Log, TEXT("%s time skip of %.2f game hours: the meters catch up"), *logTag(), skippedHours);
        advance(skippedHours, true);
    }
}

void USurvivalMeterComponent::onBloodSplashed(FGameplayTag channel, const FS_BloodSplashedMessage& message){
    if(!isServer()){
        return;
    }
    // Doc R03 raises Combat.BloodSplashed on the server for the player who was splashed.
    if(UCombatLibrary::getPlayerState(message.player.Get()) != getOwnerState()){
        return;
    }
    addBlood(message.amount, T_Combat_BloodSplashed.GetTag());
}

void USurvivalMeterComponent::onWaterEntered(FGameplayTag channel, const FS_WaterEnteredMessage& message){
    const APlayerState* playerState = getOwnerState();
    if(!isServer() || playerState == nullptr || message.actor.Get() == nullptr || message.actor.Get() != playerState->GetPawn()){
        return;
    }
    currentWaterKind = message.kind;
    // 3.4: freezing water is a one-shot bump to Illness (Doc B14 3.5). modifyMeter ignores it when Illness is switched off.
    if(message.isFreezing){
        applyImmersion(T_Survival_Event_Immersion.GetTag());
    }
}

void USurvivalMeterComponent::onWaterExited(FGameplayTag channel, const FS_WaterExitedMessage& message){
    const APlayerState* playerState = getOwnerState();
    if(!isServer() || playerState == nullptr || message.actor.Get() == nullptr || message.actor.Get() != playerState->GetPawn()){
        return;
    }
    currentWaterKind.Reset();
}

// =====================================================================================================================
// What this framework reads from the world
// =====================================================================================================================

UShelterComponent* USurvivalMeterComponent::findShelter() const{
    // The shelter component sits on the character, not on the PlayerState (Doc B14).
    const APlayerState* playerState = getOwnerState();
    AAwakenCharacter* character = playerState != nullptr ? Cast<AAwakenCharacter>(playerState->GetPawn()) : nullptr;
    return character != nullptr ? character->getShelter() : nullptr;
}

void USurvivalMeterComponent::refreshColdSource(){
    const UDA_SurvivalTuning* tuning = getTuning();
    const FGameplayTag coldTag = T_Survival_IllnessSource_Cold.GetTag();
    if(tuning == nullptr || !isMeterActive(E_SurvivalMeterType::Illness)){
        unregisterIllnessSource(coldTag);
        return;
    }
    // 3.4: the Cold source has no duration and follows the world. Doc B14 gives the rate for where the player stands (shelter, indoors,
    // fire, snow). The warm clothing of Doc R05 then reduces it (the warm-armor hook, amendment A26 to A45).
    float rate = 0.0f;
    const UWeatherSubsystem* weather = UWeatherSubsystem::get(this);
    const UShelterComponent* shelter = findShelter();
    if(weather != nullptr && shelter != nullptr){
        rate = weather->getColdExposureRate(shelter->getShelterState());
        const float warmth = UBFL_Equipment::getTotalWarmth(getOwnerState());
        const float reduction = FMath::Clamp(warmth * tuning->coldReductionPerWarmthPoint, 0.0f, tuning->maxColdReduction);
        rate *= tuning->coldRateScale * (1.0f - reduction);
    }
    if(rate > KINDA_SMALL_NUMBER){
        upsertIllnessSource(coldTag, rate, false, 0.0f, true);
    }else{
        unregisterIllnessSource(coldTag);
    }
}

float USurvivalMeterComponent::getBloodWashRate() const{
    const UDA_SurvivalTuning* tuning = getTuning();
    if(tuning == nullptr){
        return 0.0f;
    }
    float rate = 0.0f;
    // 3.7: in a river or the sea (Doc B21 water messages) ...
    if(currentWaterKind.IsSet() && tuning->washesInWaterKind(currentWaterKind.GetValue())){
        rate = tuning->bloodWashInWaterPerGameHour;
    }
    // ... or in rain without shelter (Doc B14 reports the rain strength and the shelter). The two do not add: the faster one counts.
    const UWeatherSubsystem* weather = UWeatherSubsystem::get(this);
    const UShelterComponent* shelter = findShelter();
    if(weather != nullptr && shelter != nullptr){
        const FS_ShelterState& state = shelter->getShelterState();
        if(weather->getRainStrength() >= tuning->rainWashMinStrength && state.shelterValue < tuning->rainWashMaxShelter && !state.isIndoors){
            rate = FMath::Max(rate, tuning->bloodWashInRainPerGameHour);
        }
    }
    return rate;
}
