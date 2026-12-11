#include "GameFrameworkClassTable/AwakenNetRestComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"

namespace{
    // The last position must reach every client before the channel sleeps (the moving rate is about 10 Hz).
    constexpr float restDelaySeconds = 1.0f;
}

UAwakenNetRestComponent::UAwakenNetRestComponent(){
    PrimaryComponentTick.bCanEverTick = false;
}

void UAwakenNetRestComponent::configure(E_NetRestMode inMode, float movingHz, float restHz, float cullDistanceCm, bool watchPhysics){
    AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority()){
        return;
    }
    mode = inMode;
    movingRate = FMath::Max(1.0f, movingHz);
    restRate = FMath::Max(1.0f, restHz);
    owner->SetNetUpdateFrequency(movingRate);
    owner->SetMinNetUpdateFrequency(FMath::Min(2.0f, movingRate));
    if(cullDistanceCm > 0.0f){
        owner->SetNetCullDistanceSquared(FMath::Square(cullDistanceCm));   // D3: past it the object does not exist on that guest's machine
    }
    if(watchPhysics){
        if(UPrimitiveComponent* body = Cast<UPrimitiveComponent>(owner->GetRootComponent())){
            body->BodyInstance.bGenerateWakeEvents = true;
            body->OnComponentSleep.AddDynamic(this, &UAwakenNetRestComponent::onBodySleep);
            body->OnComponentWake.AddDynamic(this, &UAwakenNetRestComponent::onBodyWake);
            watchedBody = body;
            if(!body->IsSimulatingPhysics() || !body->IsAnyRigidBodyAwake()){
                notifyRested();   // spawned asleep, or not simulating at all
            }
        }
    }
}

void UAwakenNetRestComponent::notifyRested(){
    AActor* owner = GetOwner();
    UWorld* world = GetWorld();
    if(owner == nullptr || world == nullptr || !owner->HasAuthority() || isResting){
        return;
    }
    isResting = true;
    if(mode == E_NetRestMode::LowRate){
        owner->SetNetUpdateFrequency(restRate);
        return;
    }
    owner->ForceNetUpdate();   // the resting position goes out first
    world->GetTimerManager().SetTimer(restTimer, FTimerDelegate::CreateWeakLambda(this, [this](){
        if(AActor* actor = GetOwner()){
            if(isResting){
                actor->SetNetDormancy(DORM_DormantAll);
            }
        }
    }), restDelaySeconds, false);
}

void UAwakenNetRestComponent::notifyMoving(){
    AActor* owner = GetOwner();
    if(owner == nullptr || !owner->HasAuthority()){
        return;
    }
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(restTimer);
    }
    isResting = false;
    if(owner->NetDormancy > DORM_Awake){
        owner->SetNetDormancy(DORM_Awake);   // wakes the channel; the next write is sent
    }
    owner->SetNetUpdateFrequency(movingRate);
}

void UAwakenNetRestComponent::onBodySleep(UPrimitiveComponent* sleepingComponent, FName boneName){
    notifyRested();
}

void UAwakenNetRestComponent::onBodyWake(UPrimitiveComponent* wakingComponent, FName boneName){
    notifyMoving();
}

void UAwakenNetRestComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(restTimer);
    }
    if(UPrimitiveComponent* body = watchedBody.Get()){
        body->OnComponentSleep.RemoveDynamic(this, &UAwakenNetRestComponent::onBodySleep);
        body->OnComponentWake.RemoveDynamic(this, &UAwakenNetRestComponent::onBodyWake);
    }
    Super::EndPlay(endPlayReason);
}
