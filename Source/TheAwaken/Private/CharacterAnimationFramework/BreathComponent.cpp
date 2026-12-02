#include "CharacterAnimationFramework/BreathComponent.h"
#include "CharacterAnimationFramework/AwakenMovementComponent.h"
#include "CharacterAnimationFramework/CharacterAnimationLog.h"
#include "CharacterAnimationFramework/CharacterAnimationMath.h"
#include "CharacterAnimationFramework/DA_MovementTuning.h"
#include "CharacterAnimationFramework/UCharacterAnimationSettings.h"
#include "CombatFramework/CombatComponent.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CombatFramework/02Tags/T_CombatFramework.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UBreathComponent::UBreathComponent(){
    PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(true);
}

void UBreathComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(UBreathComponent, state, COND_OwnerOnly);   // the indicator is the owner's (Doc B17)
}

void UBreathComponent::BeginPlay(){
    Super::BeginPlay();
    tuning = const_cast<UDA_MovementTuning*>(UCharacterAnimationSettings::get()->loadMovementTuning());
    combat = GetOwner() != nullptr ? GetOwner()->FindComponentByClass<UCombatComponent>() : nullptr;
    const ACharacter* character = Cast<ACharacter>(GetOwner());
    movement = character != nullptr ? Cast<UAwakenMovementComponent>(character->GetCharacterMovement()) : nullptr;
    if(movement.IsValid()){
        stateHandle = movement->onStateChanged.AddUObject(this, &UBreathComponent::handleStateChanged);
    }
    state.mode = E_BreathMode::Full;
    state.capacity = tuning != nullptr ? tuning->baseBreathSeconds : 0.0f;
}

void UBreathComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    if(movement.IsValid()){
        movement->onStateChanged.Remove(stateHandle);
    }
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(breathOutTimer);
        world->GetTimerManager().ClearTimer(drowningTimer);
        world->GetTimerManager().ClearTimer(refillTimer);
    }
    Super::EndPlay(endPlayReason);
}

void UBreathComponent::setTuningForTest(UDA_MovementTuning* newTuning){
    tuning = newTuning;
    state.capacity = tuning != nullptr ? tuning->baseBreathSeconds : 0.0f;
}

double UBreathComponent::now() const{
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return 0.0;
    }
    const AGameStateBase* gameState = world->GetGameState();
    return gameState != nullptr ? gameState->GetServerWorldTimeSeconds() : world->GetTimeSeconds();
}

float UBreathComponent::currentBreath() const{
    return FCharacterAnimationMath::breathAt(state, now());
}

bool UBreathComponent::hasBreathExtension() const{
    // Problem 17 is open (held, in the bag, worn?): no diving tool is detected yet, so breath stays at the base value.
    if(!hasLoggedExtension){
        hasLoggedExtension = true;
        CHARACTER_LOG(Verbose, GetOwner(), "hasBreathExtension: the diving tool rule is not decided yet (problem 17), base breath is used");
    }
    return false;
}

void UBreathComponent::handleStateChanged(E_LocomotionState oldState, E_LocomotionState newState){
    if(GetOwner() == nullptr || !GetOwner()->HasAuthority()){
        return;
    }
    if(newState == E_LocomotionState::Dive && oldState != E_LocomotionState::Dive){
        startDive();
    }else if(oldState == E_LocomotionState::Dive && newState != E_LocomotionState::Dive){
        endDive();
    }
}

void UBreathComponent::startDive(){
    if(tuning == nullptr || GetOwner() == nullptr || !GetOwner()->HasAuthority()){
        return;
    }
    state.capacity = hasBreathExtension() ? tuning->extendedBreathSeconds : tuning->baseBreathSeconds;
    // A diver who surfaced briefly keeps what the refill gave back.
    startDraining(FMath::Min(state.capacity, currentBreath()));
}

void UBreathComponent::startDraining(float fromValue){
    UWorld* world = GetWorld();
    if(world == nullptr){
        return;
    }
    world->GetTimerManager().ClearTimer(refillTimer);
    world->GetTimerManager().ClearTimer(drowningTimer);
    state.mode = E_BreathMode::Draining;
    state.startTime = now();
    state.startValue = FMath::Max(0.0f, fromValue);
    if(state.startValue <= KINDA_SMALL_NUMBER){
        onBreathOut();
        return;
    }
    // One timer for the moment breath runs out; nothing ticks.
    world->GetTimerManager().SetTimer(breathOutTimer, this, &UBreathComponent::onBreathOut, state.startValue, false);
}

void UBreathComponent::onBreathOut(){
    UWorld* world = GetWorld();
    if(world == nullptr || tuning == nullptr){
        return;
    }
    CHARACTER_LOG(Log, GetOwner(), "%s is out of breath", *GetNameSafe(GetOwner()));
    world->GetTimerManager().SetTimer(drowningTimer, this, &UBreathComponent::onDrowningTick, tuning->drowningIntervalSeconds, true, 0.0f);
}

void UBreathComponent::onDrowningTick(){
    if(combat == nullptr || tuning == nullptr){
        return;
    }
    // A112: Drowning with no instigator. R03 refuses it during a dialogue; R08 floors health on Peaceful.
    FS_DamageEvent damage;
    damage.victim = GetOwner();
    damage.instigator = nullptr;
    damage.amount = tuning->drowningDamageAmount;
    damage.amountBefore = tuning->drowningDamageAmount;
    damage.damageTypeTag = T_DamageType_Drowning;
    combat->applyDamage(damage);
    CHARACTER_LOG(Log, GetOwner(), "%s drowning damage %.1f", *GetNameSafe(GetOwner()), tuning->drowningDamageAmount);
}

void UBreathComponent::drownTickForTest(){
    onDrowningTick();
}

void UBreathComponent::endDive(){
    UWorld* world = GetWorld();
    if(world == nullptr || tuning == nullptr){
        return;
    }
    world->GetTimerManager().ClearTimer(breathOutTimer);
    world->GetTimerManager().ClearTimer(drowningTimer);
    const float value = currentBreath();
    state.mode = E_BreathMode::Refilling;
    state.startTime = now();
    state.startValue = value;
    // About 10 seconds from empty to full (data).
    state.refillRate = state.capacity / FMath::Max(0.1f, tuning->breathRefillSeconds);
    const float secondsToFull = (state.capacity - value) / FMath::Max(KINDA_SMALL_NUMBER, state.refillRate);
    if(secondsToFull <= KINDA_SMALL_NUMBER){
        onRefilled();
        return;
    }
    world->GetTimerManager().SetTimer(refillTimer, this, &UBreathComponent::onRefilled, secondsToFull, false);
}

void UBreathComponent::onRefilled(){
    state.mode = E_BreathMode::Full;
    state.startValue = state.capacity;
    CHARACTER_LOG(Log, GetOwner(), "%s breath refilled", *GetNameSafe(GetOwner()));
}

void UBreathComponent::setBreathForTest(float seconds){
    if(GetOwner() == nullptr || !GetOwner()->HasAuthority()){
        return;
    }
    if(state.mode == E_BreathMode::Draining){
        startDraining(seconds);
    }else{
        state.startValue = FMath::Clamp(seconds, 0.0f, state.capacity);
        state.startTime = now();
    }
    CHARACTER_LOG(Log, GetOwner(), "%s breath set to %.1f s", *GetNameSafe(GetOwner()), seconds);
}
