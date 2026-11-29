#include "SurvivalTickFramework/SurvivalMeterComponent.h"
#include "SurvivalTickFramework/SurvivalServices.h"
#include "SurvivalTickFramework/SurvivalMathLibrary.h"
#include "SurvivalTickFramework/SurvivalLog.h"
#include "SurvivalTickFramework/DA_SurvivalMeterDefinition.h"
#include "SurvivalTickFramework/DA_SurvivalTuning.h"
#include "SurvivalTickFramework/02Tags/T_SurvivalTickFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/02Tags/T_ItemInventoryFramework.h"
#include "StatsFramework/StatsLibrary.h"
#include "StatsFramework/VitalsRegenComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameplayEffect.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "GameFrameworkClassTable/AwakenPlayerState.h"
#include "CheckpointRespawnFramework/00Enums/E_CheckpointRespawnFramework.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "TimeFramework/TimeSubsystem.h"

// =====================================================================================================================
// Set-up, the timer and the replicated state
// =====================================================================================================================

USurvivalMeterComponent::USurvivalMeterComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void USurvivalMeterComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    // Doc B03 section 10: another player does not need your exact Hunger value (Doc02 8).
    DOREPLIFETIME_CONDITION(USurvivalMeterComponent, meters, COND_OwnerOnly);
    DOREPLIFETIME_CONDITION(USurvivalMeterComponent, bloodAmount, COND_OwnerOnly);
}

void USurvivalMeterComponent::BeginPlay(){
    Super::BeginPlay();
    if(!isServer()){
        return;
    }
    initializeMeters();
    registerListeners();
    startStepTimer();
}

void USurvivalMeterComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    if(isServer()){
        stopStepTimer();
        unregisterListeners();
        // The effects belong to the Ability System Component of the PlayerState, which goes away with it. Removing them is harmless.
        TArray<E_SurvivalMeterType> types;
        tierEffectHandles.GetKeys(types);
        for(const E_SurvivalMeterType type : types){
            removeTierEffect(type);
        }
    }
    Super::EndPlay(endPlayReason);
}

void USurvivalMeterComponent::initializeMeters(){
    meters.Reset();
    illnessSources.Reset();
    hpDrainRemainder.Reset();
    bloodAmount = 0.0f;
    bloodWasAboveThreshold = false;

    const USurvivalServices* services = USurvivalServices::get(this);
    if(services == nullptr || !services->isReady()){
        UE_LOG(LogAwakenSurvival, Error, TEXT("%s no meter data: set the meter definitions and the tuning in Project Settings -> Game -> Awaken Survival"), *logTag());
        return;
    }
    // 3.1: at world creation every meter starts full or healthy (Hunger, Thirst and Fatigue full, Illness empty).
    for(const UDA_SurvivalMeterDefinition* definition : services->getDefinitions()){
        FS_SurvivalMeterState state;
        state.meterType = definition->meterType;
        state.currentValue = FMath::Clamp(definition->startValue, 0.0f, definition->maxValue);
        state.currentTierIndex = 0;
        meters.Add(state);
    }
    for(int32 index = 0; index < meters.Num(); index++){
        evaluateTier(index);
    }
    UE_LOG(LogAwakenSurvival, Log, TEXT("%s meters created: %s"), *logTag(), *describe());
}

void USurvivalMeterComponent::startStepTimer(){
    UWorld* world = GetWorld();
    const UDA_SurvivalTuning* tuning = getTuning();
    if(world == nullptr || tuning == nullptr){
        return;
    }
    lastStepSeconds = world->GetTimeSeconds();
    world->GetTimerManager().SetTimer(stepTimer, this, &USurvivalMeterComponent::onStep, FMath::Max(0.5f, tuning->stepIntervalSeconds), true);
}

void USurvivalMeterComponent::stopStepTimer(){
    UWorld* world = GetWorld();
    if(world != nullptr){
        world->GetTimerManager().ClearTimer(stepTimer);
    }
}

void USurvivalMeterComponent::onStep(){
    UWorld* world = GetWorld();
    const UDA_SurvivalTuning* tuning = getTuning();
    if(world == nullptr || tuning == nullptr){
        return;
    }
    // The elapsed time is measured, not assumed, so a late timer does not lose time. It is capped so a hitch cannot starve the player in one step.
    const float now = world->GetTimeSeconds();
    const float elapsed = FMath::Clamp(now - lastStepSeconds, 0.0f, tuning->maxStepSeconds);
    lastStepSeconds = now;

    // Frozen while Restrained (Doc B02 4.5). Arriving and Dead are frozen too (a guide addition, Appendix A #15). The clock above still moves, so there is no catching up afterwards.
    if(isFrozen()){
        return;
    }
    const UTimeSubsystem* time = UTimeSubsystem::get(this);
    const float realSecondsPerGameDay = time != nullptr ? time->getRealSecondsPerGameDay() : 0.0f;
    const float gameHours = USurvivalMathLibrary::secondsToGameHours(elapsed, realSecondsPerGameDay);
    if(gameHours <= 0.0f){
        return;
    }
    refreshColdSource();
    advance(gameHours, true);
    advanceBlood(gameHours);
}

// =====================================================================================================================
// One step of the meters (3.1)
// =====================================================================================================================

void USurvivalMeterComponent::advance(float gameHours, bool tickSourceTimers){
    const UDA_SurvivalTuning* tuning = getTuning();
    if(tuning == nullptr){
        return;
    }
    for(int32 index = 0; index < meters.Num(); index++){
        const E_SurvivalMeterType type = meters[index].meterType;
        const UDA_SurvivalMeterDefinition* definition = getDefinition(type);
        if(definition == nullptr){
            continue;
        }
        if(!isMeterActive(type)){
            // 3.6: a meter that Peaceful switched off does not tick and applies no tier effect.
            if(meters[index].currentTierIndex != 0){
                setTier(index, 0);
            }
            hpDrainRemainder.Remove(type);
            continue;
        }
        float ratePerGameHour = definition->baselineDecayRatePerGameHour;
        if(type == E_SurvivalMeterType::Illness){
            // 3.4: Illness has no constant rate. It is the sum of the registered sources, with a cap.
            ratePerGameHour = USurvivalMathLibrary::sumIllnessRate(illnessSources, tuning->illnessRateCapPerGameHour);
        }
        meters[index].currentValue = USurvivalMathLibrary::stepValue(meters[index].currentValue, ratePerGameHour, gameHours, definition->maxValue);
        evaluateTier(index);
        payHpDrain(index, gameHours);
    }
    if(tickSourceTimers){
        tickIllnessSources(gameHours);
    }
}

void USurvivalMeterComponent::tickIllnessSources(float gameHours){
    bool changed = false;
    for(int32 index = illnessSources.Num() - 1; index >= 0; index--){
        if(!illnessSources[index].hasDuration){
            continue;
        }
        illnessSources[index].timeLeftHours -= gameHours;
        if(illnessSources[index].timeLeftHours <= 0.0f){
            UE_LOG(LogAwakenSurvival, Log, TEXT("%s illness source %s ended by itself"), *logTag(), *illnessSources[index].sourceTag.ToString());
            illnessSources.RemoveAt(index);
            changed = true;
        }
    }
    if(changed){
        syncIllnessSourceTags();
    }
}

void USurvivalMeterComponent::evaluateTier(int32 meterIndex){
    if(!meters.IsValidIndex(meterIndex)){
        return;
    }
    const UDA_SurvivalMeterDefinition* definition = getDefinition(meters[meterIndex].meterType);
    if(definition == nullptr){
        return;
    }
    const int32 newTier = USurvivalMathLibrary::computeTier(meters[meterIndex].currentValue, definition->tierThresholds, definition->worseWhenHigher);
    if(newTier != meters[meterIndex].currentTierIndex){
        setTier(meterIndex, newTier);
    }
}

void USurvivalMeterComponent::setTier(int32 meterIndex, int32 newTier){
    FS_SurvivalMeterState& meter = meters[meterIndex];
    const E_SurvivalMeterType type = meter.meterType;
    const int32 oldTier = meter.currentTierIndex;

    removeTierEffect(type);
    meter.currentTierIndex = newTier;
    applyTierEffect(type, newTier);

    UE_LOG(LogAwakenSurvival, Log, TEXT("%s %s tier %d -> %d (value %.1f)"), *logTag(), *UEnum::GetValueAsString(type), oldTier, newTier, meter.currentValue);

    // Doc R08: the regeneration limit and the stamina multipliers depend on the tier, so the regeneration timers must look again (an event, never polling).
    reevaluateRegen();
    raiseTierChanged(type, oldTier, newTier);
}

void USurvivalMeterComponent::applyTierEffect(E_SurvivalMeterType meterType, int32 tier){
    const UDA_SurvivalMeterDefinition* definition = getDefinition(meterType);
    if(definition == nullptr || tier <= 0 || !definition->tierEffects.IsValidIndex(tier) || definition->tierEffects[tier].Get() == nullptr){
        return;
    }
    UAbilitySystemComponent* abilitySystem = getAbilitySystem();
    if(abilitySystem == nullptr){
        return;
    }
    FGameplayEffectContextHandle context = abilitySystem->MakeEffectContext();
    context.AddSourceObject(this);
    const FGameplayEffectSpecHandle spec = abilitySystem->MakeOutgoingSpec(definition->tierEffects[tier], 1.0f, context);
    if(!spec.IsValid()){
        UE_LOG(LogAwakenSurvival, Warning, TEXT("%s could not make the tier effect of %s tier %d"), *logTag(), *UEnum::GetValueAsString(meterType), tier);
        return;
    }
    tierEffectHandles.Add(meterType, abilitySystem->ApplyGameplayEffectSpecToSelf(*spec.Data.Get()));
}

void USurvivalMeterComponent::removeTierEffect(E_SurvivalMeterType meterType){
    const FActiveGameplayEffectHandle* handle = tierEffectHandles.Find(meterType);
    UAbilitySystemComponent* abilitySystem = getAbilitySystem();
    if(handle != nullptr && abilitySystem != nullptr){
        abilitySystem->RemoveActiveGameplayEffect(*handle);
    }
    tierEffectHandles.Remove(meterType);
}

void USurvivalMeterComponent::payHpDrain(int32 meterIndex, float gameHours){
    const FS_SurvivalMeterState& meter = meters[meterIndex];
    const UDA_SurvivalMeterDefinition* definition = getDefinition(meter.meterType);
    const UDA_SurvivalTuning* tuning = getTuning();
    if(definition == nullptr || tuning == nullptr){
        return;
    }
    const float drainPerGameHour = definition->getHpDrainForTier(meter.currentTierIndex);
    if(drainPerGameHour <= 0.0f || !definition->drainDamageTypeTag.IsValid()){
        hpDrainRemainder.Remove(meter.meterType);
        return;
    }
    // Health is paid in whole chunks, so the player is not hit by a fraction of a point at every step.
    float& remainder = hpDrainRemainder.FindOrAdd(meter.meterType);
    remainder += drainPerGameHour * gameHours;
    const float chunk = FMath::Max(0.1f, tuning->hpDrainChunk);
    int32 payments = 0;
    while(remainder >= chunk && payments < 100){
        remainder -= chunk;
        payments++;
        // The normal damage path of Doc R03 3.7, through the seam: DamageType.* bypasses armor, Block and Dodge, is refused in a dialogue,
        // is floored on Peaceful, and cannot kill a Downed player (Doc B02 3.5).
        const UInventoryServices* registry = UInventoryServices::get(this);
        if(registry != nullptr){
            registry->damagePlayer(getOwnerState(), chunk, definition->drainDamageTypeTag);
        }
        UE_LOG(LogAwakenSurvival, Verbose, TEXT("%s %s drains %.1f health (%s)"), *logTag(), *UEnum::GetValueAsString(meter.meterType), chunk, *definition->drainDamageTypeTag.ToString());
    }
}

// =====================================================================================================================
// Commands
// =====================================================================================================================

void USurvivalMeterComponent::modifyMeter(E_SurvivalMeterType meterType, float delta, FGameplayTag sourceTag){
    if(!isServer()){
        UE_LOG(LogAwakenSurvival, Warning, TEXT("%s modifyMeter runs on the server only"), *logTag());
        return;
    }
    const int32 index = findMeterIndex(meterType);
    const UDA_SurvivalMeterDefinition* definition = getDefinition(meterType);
    if(index == INDEX_NONE || definition == nullptr){
        return;
    }
    if(!isMeterActive(meterType)){
        UE_LOG(LogAwakenSurvival, Verbose, TEXT("%s modifyMeter %s ignored: the meter is switched off"), *logTag(), *UEnum::GetValueAsString(meterType));
        return;
    }
    meters[index].currentValue = FMath::Clamp(meters[index].currentValue + delta, 0.0f, definition->maxValue);
    UE_LOG(LogAwakenSurvival, Log, TEXT("%s modifyMeter %s %+.1f from %s -> %.1f"), *logTag(), *UEnum::GetValueAsString(meterType), delta, *sourceTag.ToString(), meters[index].currentValue);
    evaluateTier(index);
}

void USurvivalMeterComponent::setMeterValue(E_SurvivalMeterType meterType, float value, FGameplayTag sourceTag){
    if(!isServer()){
        return;
    }
    const int32 index = findMeterIndex(meterType);
    const UDA_SurvivalMeterDefinition* definition = getDefinition(meterType);
    if(index == INDEX_NONE || definition == nullptr){
        return;
    }
    meters[index].currentValue = FMath::Clamp(value, 0.0f, definition->maxValue);
    UE_LOG(LogAwakenSurvival, Log, TEXT("%s setMeterValue %s = %.1f from %s"), *logTag(), *UEnum::GetValueAsString(meterType), meters[index].currentValue, *sourceTag.ToString());
    if(isMeterActive(meterType)){
        evaluateTier(index);
    }
}

void USurvivalMeterComponent::registerIllnessSource(FGameplayTag sourceTag, float ratePerGameHour, float durationHours){
    if(!isServer()){
        return;
    }
    if(!isMeterActive(E_SurvivalMeterType::Illness)){
        UE_LOG(LogAwakenSurvival, Verbose, TEXT("%s registerIllnessSource %s ignored: Illness is switched off"), *logTag(), *sourceTag.ToString());
        return;
    }
    upsertIllnessSource(sourceTag, ratePerGameHour, durationHours > 0.0f, durationHours, false);
}

void USurvivalMeterComponent::unregisterIllnessSource(FGameplayTag sourceTag){
    if(!isServer()){
        return;
    }
    const int32 removed = illnessSources.RemoveAll([&sourceTag](const FS_IllnessSource& source){
        return source.sourceTag == sourceTag;
    });
    if(removed > 0){
        UE_LOG(LogAwakenSurvival, Log, TEXT("%s illness source %s removed"), *logTag(), *sourceTag.ToString());
        syncIllnessSourceTags();
    }
}

void USurvivalMeterComponent::upsertIllnessSource(const FGameplayTag& sourceTag, float ratePerGameHour, bool hasDuration, float durationHours, bool quiet){
    FS_IllnessSource* existing = illnessSources.FindByPredicate([&sourceTag](const FS_IllnessSource& source){
        return source.sourceTag == sourceTag;
    });
    if(existing != nullptr){
        // The same source never stacks with itself: registering it again refreshes it (Index A100).
        const bool rateChanged = !FMath::IsNearlyEqual(existing->ratePerGameHour, ratePerGameHour);
        existing->ratePerGameHour = ratePerGameHour;
        existing->hasDuration = hasDuration;
        existing->timeLeftHours = hasDuration ? durationHours : 0.0f;
        if(!quiet){
            UE_LOG(LogAwakenSurvival, Log, TEXT("%s illness source %s refreshed: %.2f per hour, %s"), *logTag(), *sourceTag.ToString(), ratePerGameHour, hasDuration ? *FString::Printf(TEXT("%.1f hours left"), durationHours) : TEXT("no duration"));
        }else if(rateChanged){
            UE_LOG(LogAwakenSurvival, Verbose, TEXT("%s illness source %s rate now %.2f per hour"), *logTag(), *sourceTag.ToString(), ratePerGameHour);
        }
        return;
    }
    FS_IllnessSource source;
    source.sourceTag = sourceTag;
    source.ratePerGameHour = ratePerGameHour;
    source.hasDuration = hasDuration;
    source.timeLeftHours = hasDuration ? durationHours : 0.0f;
    illnessSources.Add(source);
    UE_LOG(LogAwakenSurvival, Log, TEXT("%s illness source %s added: %.2f per hour, %s"), *logTag(), *sourceTag.ToString(), ratePerGameHour, hasDuration ? *FString::Printf(TEXT("%.1f hours"), durationHours) : TEXT("no duration"));
    syncIllnessSourceTags();
}

void USurvivalMeterComponent::syncIllnessSourceTags(){
    const int32 index = findMeterIndex(E_SurvivalMeterType::Illness);
    if(index == INDEX_NONE){
        return;
    }
    meters[index].activeSourceTags.Reset();
    for(const FS_IllnessSource& source : illnessSources){
        meters[index].activeSourceTags.Add(source.sourceTag);
    }
}

void USurvivalMeterComponent::applyImmersion(FGameplayTag sourceTag){
    const UDA_SurvivalTuning* tuning = getTuning();
    if(!isServer() || tuning == nullptr){
        return;
    }
    modifyMeter(E_SurvivalMeterType::Illness, tuning->immersionIllnessBump, sourceTag);
}

void USurvivalMeterComponent::applySleepCost(){
    if(!isServer()){
        return;
    }
    for(int32 index = 0; index < meters.Num(); index++){
        const UDA_SurvivalMeterDefinition* definition = getDefinition(meters[index].meterType);
        if(definition == nullptr || definition->sleepRule != E_SurvivalSleepRule::Cost || !isMeterActive(meters[index].meterType)){
            continue;
        }
        const float before = meters[index].currentValue;
        meters[index].currentValue = USurvivalMathLibrary::applySleepCost(before, definition->maxValue, definition->sleepCostHalfFraction, definition->sleepCostHighFactor, definition->sleepCostLowFactor);
        UE_LOG(LogAwakenSurvival, Log, TEXT("%s sleep cost %s %.1f -> %.1f"), *logTag(), *UEnum::GetValueAsString(meters[index].meterType), before, meters[index].currentValue);
        evaluateTier(index);
    }
}

void USurvivalMeterComponent::onSuccessfulSleep(){
    if(!isServer()){
        return;
    }
    for(int32 index = 0; index < meters.Num(); index++){
        const UDA_SurvivalMeterDefinition* definition = getDefinition(meters[index].meterType);
        if(definition == nullptr || definition->sleepRule != E_SurvivalSleepRule::ResetToMax || !isMeterActive(meters[index].meterType)){
            continue;
        }
        UE_LOG(LogAwakenSurvival, Log, TEXT("%s sleep resets %s %.1f -> %.1f"), *logTag(), *UEnum::GetValueAsString(meters[index].meterType), meters[index].currentValue, definition->maxValue);
        meters[index].currentValue = definition->maxValue;
        evaluateTier(index);
    }
    // The wake regeneration of Doc R08 S9. It runs after the sleep cost, because the hunger and thirst tiers set the regeneration cap.
    UStatsLibrary::regenerateToCap(getOwnerState());
}

void USurvivalMeterComponent::applyRespawnState(float hungerThirstPercent){
    if(!isServer()){
        return;
    }
    for(int32 index = 0; index < meters.Num(); index++){
        const UDA_SurvivalMeterDefinition* definition = getDefinition(meters[index].meterType);
        if(definition == nullptr || !definition->resetsOnRespawn){
            continue;   // Illness and Fatigue are not changed by a respawn (Index A96, question 140)
        }
        // Doc B02 3.2 (S2-F16): a minimum, never lowered: a player who dies with full hunger keeps it.
        const float target = definition->maxValue * FMath::Clamp(hungerThirstPercent, 0.0f, 100.0f) / 100.0f;
        meters[index].currentValue = FMath::Max(meters[index].currentValue, target);
        evaluateTier(index);
    }
    setBlood(0.0f, FGameplayTag());
    currentWaterKind.Reset();   // a death in the water sends no Water.Exited
    UE_LOG(LogAwakenSurvival, Log, TEXT("%s respawn state applied: hunger and thirst %.0f percent, blood removed"), *logTag(), hungerThirstPercent);
}

// =====================================================================================================================
// Blood (3.7)
// =====================================================================================================================

void USurvivalMeterComponent::addBlood(float amount, FGameplayTag sourceTag){
    if(!isServer() || amount <= 0.0f){
        return;
    }
    setBlood(bloodAmount + amount, sourceTag);
}

void USurvivalMeterComponent::setBloodAmount(float amount){
    if(isServer()){
        setBlood(amount, FGameplayTag());
    }
}

void USurvivalMeterComponent::setBlood(float newAmount, const FGameplayTag& sourceTag){
    const UDA_SurvivalTuning* tuning = getTuning();
    const float maxAmount = tuning != nullptr ? tuning->bloodMaxAmount : 100.0f;
    const float oldAmount = bloodAmount;
    bloodAmount = FMath::Clamp(newAmount, 0.0f, maxAmount);
    if(FMath::IsNearlyEqual(oldAmount, bloodAmount)){
        return;
    }
    UE_LOG(LogAwakenSurvival, Log, TEXT("%s blood %.1f -> %.1f (%s)"), *logTag(), oldAmount, bloodAmount, *sourceTag.ToString());

    // 3.8: any blood limits health regeneration, so crossing zero (either way) is the moment to look again.
    if((oldAmount > 0.0f) != (bloodAmount > 0.0f)){
        reevaluateRegen();
    }
    if(bloodAmount <= 0.0f){
        unregisterIllnessSource(T_Survival_IllnessSource_Blood.GetTag());
        bloodWasAboveThreshold = false;
    }else if(tuning != nullptr){
        const bool isAbove = bloodAmount >= tuning->bloodIllnessThreshold;
        if(isAbove && !bloodWasAboveThreshold){
            rollBloodIllness();   // one roll each time the amount rises across the threshold
        }
        bloodWasAboveThreshold = isAbove;
    }
    raiseBloodChanged();
}

void USurvivalMeterComponent::rollBloodIllness(){
    const UDA_SurvivalTuning* tuning = getTuning();
    if(tuning == nullptr || !isMeterActive(E_SurvivalMeterType::Illness)){
        return;
    }
    if(FMath::FRand() < tuning->bloodIllnessChance){
        registerIllnessSource(T_Survival_IllnessSource_Blood.GetTag(), tuning->getSourceRate(T_Survival_IllnessSource_Blood.GetTag()), tuning->bloodSourceDurationHours);
    }
}

void USurvivalMeterComponent::advanceBlood(float gameHours){
    if(bloodAmount <= 0.0f){
        return;
    }
    const float washPerGameHour = getBloodWashRate();
    if(washPerGameHour > 0.0f){
        setBlood(USurvivalMathLibrary::washBlood(bloodAmount, washPerGameHour, gameHours), FGameplayTag());
    }
}

// =====================================================================================================================
// Queries
// =====================================================================================================================

FS_SurvivalMeterState USurvivalMeterComponent::getMeterState(E_SurvivalMeterType meterType) const{
    const int32 index = findMeterIndex(meterType);
    if(index != INDEX_NONE){
        return meters[index];
    }
    FS_SurvivalMeterState empty;
    empty.meterType = meterType;
    return empty;
}

bool USurvivalMeterComponent::isHungryOrThirsty() const{
    for(const FS_SurvivalMeterState& meter : meters){
        if(meter.meterType != E_SurvivalMeterType::Hunger && meter.meterType != E_SurvivalMeterType::Thirst){
            continue;
        }
        const UDA_SurvivalMeterDefinition* definition = getDefinition(meter.meterType);
        // 3.8: "at or below" in the words of the spec means "at this tier or a worse one". Tier indexes grow with the trouble.
        if(definition != nullptr && definition->healthRegenLimitTierIndex >= 0 && meter.currentTierIndex >= definition->healthRegenLimitTierIndex){
            return true;
        }
    }
    return false;
}

bool USurvivalMeterComponent::isIll() const{
    // 3.8 (PROPOSED meaning): ill means the Illness meter is above its lowest tier.
    const int32 index = findMeterIndex(E_SurvivalMeterType::Illness);
    return index != INDEX_NONE && meters[index].currentTierIndex > 0;
}

bool USurvivalMeterComponent::hasBlood() const{
    return bloodAmount > 0.0f;
}

float USurvivalMeterComponent::getBloodAmount() const{
    return bloodAmount;
}

// =====================================================================================================================
// Save (Doc R13) and the dev helpers
// =====================================================================================================================

bool USurvivalMeterComponent::getSnapshotForSave(FS_SurvivalSaveRecord& record) const{
    if(meters.Num() == 0){
        return false;   // nothing new to say: Save keeps the previous record
    }
    record = FS_SurvivalSaveRecord();
    for(const FS_SurvivalMeterState& meter : meters){
        FS_SurvivalMeterSaveRecord meterRecord;
        meterRecord.meterType = meter.meterType;
        meterRecord.currentValue = meter.currentValue;
        if(meter.meterType == E_SurvivalMeterType::Illness){
            for(const FS_IllnessSource& source : illnessSources){
                if(!source.hasDuration){
                    continue;   // Cold is not saved: it is derived from the world after loading
                }
                FS_IllnessSourceSaveRecord sourceRecord;
                sourceRecord.sourceTag = source.sourceTag.GetTagName();
                sourceRecord.timeLeftHours = source.timeLeftHours;
                meterRecord.activeSources.Add(sourceRecord);
            }
        }
        record.meters.Add(meterRecord);
    }
    record.bloodAmount = bloodAmount;
    return true;
}

bool USurvivalMeterComponent::restoreFromSnapshot(const FS_SurvivalSaveRecord& record){
    if(!isServer()){
        UE_LOG(LogAwakenSurvival, Error, TEXT("%s restore runs on the server only"), *logTag());
        return false;   // a wrong caller, never a content problem
    }
    const UDA_SurvivalTuning* tuning = getTuning();
    if(tuning == nullptr || meters.Num() == 0){
        // False here would fail the whole character load (T_Save_FailReason_RestoreFailed, then PlayerRestoreFailed in GameFlow), and a missing
        // content asset is not the player's save. Nothing is lost: while there are no meters getSnapshotForSave returns false, and Save then keeps
        // the previous record, so the next load with the content in place restores it.
        UE_LOG(LogAwakenSurvival, Warning, TEXT("%s restore skipped: no meter data (set the meter definitions and the tuning in Project Settings). The saved meters are kept."), *logTag());
        return true;
    }
    illnessSources.Reset();
    hpDrainRemainder.Reset();
    for(const FS_SurvivalMeterSaveRecord& meterRecord : record.meters){
        const int32 index = findMeterIndex(meterRecord.meterType);
        const UDA_SurvivalMeterDefinition* definition = getDefinition(meterRecord.meterType);
        if(index == INDEX_NONE || definition == nullptr){
            continue;   // a meter that no longer exists is dropped
        }
        meters[index].currentValue = FMath::Clamp(meterRecord.currentValue, 0.0f, definition->maxValue);
        for(const FS_IllnessSourceSaveRecord& sourceRecord : meterRecord.activeSources){
            const FGameplayTag sourceTag = FGameplayTag::RequestGameplayTag(sourceRecord.sourceTag, false);
            if(!sourceTag.IsValid()){
                UE_LOG(LogAwakenSurvival, Warning, TEXT("%s restore: unknown illness source %s dropped"), *logTag(), *sourceRecord.sourceTag.ToString());
                continue;
            }
            // The rate is read from the tuning of today, like the tier, so a balance pass does not desync saved games.
            upsertIllnessSource(sourceTag, tuning->getSourceRate(sourceTag), true, sourceRecord.timeLeftHours, true);
        }
    }
    bloodAmount = FMath::Clamp(record.bloodAmount, 0.0f, tuning->bloodMaxAmount);
    if(bloodAmount <= 0.0f){
        unregisterIllnessSource(T_Survival_IllnessSource_Blood.GetTag());
    }
    bloodWasAboveThreshold = bloodAmount >= tuning->bloodIllnessThreshold;
    // Tier is not stored: derive it again from the restored value, and apply its effect (3.4, section 7).
    for(int32 index = 0; index < meters.Num(); index++){
        if(isMeterActive(meters[index].meterType)){
            evaluateTier(index);
        }
    }
    syncIllnessSourceTags();
    reevaluateRegen();
    UE_LOG(LogAwakenSurvival, Log, TEXT("%s restored: %s"), *logTag(), *describe());
    return true;
}

#if !UE_BUILD_SHIPPING
void USurvivalMeterComponent::devAdvanceGameHours(float gameHours){
    if(isServer() && gameHours > 0.0f){
        refreshColdSource();
        advance(gameHours, true);
        advanceBlood(gameHours);
    }
}
#endif

FString USurvivalMeterComponent::describe() const{
    FString text;
    for(const FS_SurvivalMeterState& meter : meters){
        text += FString::Printf(TEXT("%s %.1f (tier %d)  "), *UEnum::GetValueAsString(meter.meterType), meter.currentValue, meter.currentTierIndex);
    }
    text += FString::Printf(TEXT("blood %.1f"), bloodAmount);
    if(isServer() && illnessSources.Num() > 0){
        text += TEXT("  sources:");
        for(const FS_IllnessSource& source : illnessSources){
            text += FString::Printf(TEXT(" %s(%.2f/h%s)"), *source.sourceTag.ToString(), source.ratePerGameHour, source.hasDuration ? *FString::Printf(TEXT(", %.1f h left"), source.timeLeftHours) : TEXT(""));
        }
    }
    return text;
}

// =====================================================================================================================
// Replication (section 10)
// =====================================================================================================================

void USurvivalMeterComponent::OnRep_meters(const TArray<FS_SurvivalMeterState>& oldMeters){
    // The owning client raises the same messages as the host, from the change it just received (Doc02 19.2: Server, then local to the owning player).
    for(const FS_SurvivalMeterState& meter : meters){
        // A meter the client has not seen before (the first replication after joining or reconnecting) starts from tier 0, so a player who arrives
        // in tier 2 still gets one TierChanged 0 -> 2 and the listeners do not miss the starting state.
        int32 oldTier = 0;
        for(const FS_SurvivalMeterState& before : oldMeters){
            if(before.meterType == meter.meterType){
                oldTier = before.currentTierIndex;
                break;
            }
        }
        if(oldTier != meter.currentTierIndex){
            raiseTierChanged(meter.meterType, oldTier, meter.currentTierIndex);
        }
    }
}

void USurvivalMeterComponent::OnRep_bloodAmount(float oldAmount){
    raiseBloodChanged();
}

// =====================================================================================================================
// Helpers
// =====================================================================================================================

bool USurvivalMeterComponent::isServer() const{
    return GetOwner() != nullptr && GetOwner()->HasAuthority();
}

bool USurvivalMeterComponent::isOwnerLocal() const{
    const APlayerState* playerState = getOwnerState();
    const APlayerController* controller = playerState != nullptr ? playerState->GetPlayerController() : nullptr;
    return controller != nullptr && controller->IsLocalController();
}

bool USurvivalMeterComponent::isFrozen() const{
    const AAwakenPlayerState* playerState = Cast<AAwakenPlayerState>(GetOwner());
    if(playerState == nullptr){
        return false;
    }
    // TEMPORARY accessor until Doc B02 owns the life state. Restrained is the spec rule (Doc B02 4.5). Downed is NOT frozen: the meters run while Downed but cannot kill (Doc B02 3.5).
    const E_PlayerLifeState state = playerState->getLifeState();
    return state == E_PlayerLifeState::Restrained || state == E_PlayerLifeState::Arriving || state == E_PlayerLifeState::Dead;
}

bool USurvivalMeterComponent::isMeterActive(E_SurvivalMeterType meterType) const{
    const USurvivalServices* services = USurvivalServices::get(this);
    return services != nullptr && services->isMeterActive(meterType);
}

APlayerState* USurvivalMeterComponent::getOwnerState() const{
    return Cast<APlayerState>(GetOwner());
}

UAbilitySystemComponent* USurvivalMeterComponent::getAbilitySystem() const{
    return UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
}

UGameplayMessageSubsystem* USurvivalMeterComponent::getMessages() const{
    // Not UGameplayMessageSubsystem::Get(...): it asserts when the game instance is already gone (world teardown).
    const UWorld* world = GetWorld();
    UGameInstance* gameInstance = world != nullptr ? world->GetGameInstance() : nullptr;
    return gameInstance != nullptr ? gameInstance->GetSubsystem<UGameplayMessageSubsystem>() : nullptr;
}

const UDA_SurvivalMeterDefinition* USurvivalMeterComponent::getDefinition(E_SurvivalMeterType meterType) const{
    const USurvivalServices* services = USurvivalServices::get(this);
    return services != nullptr ? services->findDefinition(meterType) : nullptr;
}

const UDA_SurvivalTuning* USurvivalMeterComponent::getTuning() const{
    const USurvivalServices* services = USurvivalServices::get(this);
    return services != nullptr ? services->getTuning() : nullptr;
}

int32 USurvivalMeterComponent::findMeterIndex(E_SurvivalMeterType meterType) const{
    for(int32 index = 0; index < meters.Num(); index++){
        if(meters[index].meterType == meterType){
            return index;
        }
    }
    return INDEX_NONE;
}

FString USurvivalMeterComponent::logTag() const{
    return FString::Printf(TEXT("[%s][%s]"), *UStatsLibrary::getRoleName(GetOwner()), *UStatsLibrary::getPlayerId(GetOwner()));
}

void USurvivalMeterComponent::reevaluateRegen() const{
    if(!isServer() || GetOwner() == nullptr){
        return;
    }
    UVitalsRegenComponent* regen = GetOwner()->FindComponentByClass<UVitalsRegenComponent>();
    if(regen != nullptr){
        regen->reevaluate();
    }
}

void USurvivalMeterComponent::raiseTierChanged(E_SurvivalMeterType meterType, int32 oldTier, int32 newTier) const{
    // Section 9 and Doc02 19.2: Server, then local to the owning player. On the host that is the host's own player only.
    if(!isOwnerLocal()){
        return;
    }
    UGameplayMessageSubsystem* messages = getMessages();
    if(messages == nullptr){
        return;
    }
    FS_SurvivalTierChangedMessage message;
    message.meterType = meterType;
    message.meterTag = USurvivalServices::meterTagFor(meterType);
    message.oldTier = oldTier;
    message.newTier = newTier;
    messages->BroadcastMessage(T_Survival_Meter_TierChanged.GetTag(), message);
    UE_LOG(LogAwakenSurvival, Verbose, TEXT("%s TierChanged raised locally: %s %d -> %d"), *logTag(), *UEnum::GetValueAsString(meterType), oldTier, newTier);

    // CriticalThresholdReached is separate, so the UI can single out "you are about to lose health" without reading tier numbers.
    const UDA_SurvivalMeterDefinition* definition = getDefinition(meterType);
    const int32 firstDrainTier = definition != nullptr ? definition->getFirstDrainTier() : INDEX_NONE;
    if(firstDrainTier != INDEX_NONE && oldTier < firstDrainTier && newTier >= firstDrainTier){
        FS_SurvivalCriticalMessage critical;
        critical.meterType = meterType;
        critical.meterTag = message.meterTag;
        messages->BroadcastMessage(T_Survival_Meter_CriticalThresholdReached.GetTag(), critical);
    }
}

void USurvivalMeterComponent::raiseBloodChanged() const{
    if(!isOwnerLocal()){
        return;
    }
    UGameplayMessageSubsystem* messages = getMessages();
    const UDA_SurvivalTuning* tuning = getTuning();
    if(messages == nullptr){
        return;
    }
    FS_SurvivalBloodChangedMessage message;
    message.amount = bloodAmount;
    message.maxAmount = tuning != nullptr ? tuning->bloodMaxAmount : 100.0f;
    messages->BroadcastMessage(T_Survival_Blood_Changed.GetTag(), message);
}
