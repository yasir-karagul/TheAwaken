// Public/GameFrameworkClassTable/AwakenNetRestComponent.h
// FIX-4 (D2, D3): how a numerous world object replicates once it comes to rest. Loose items, corpses and death bags create one in their
// constructor and configure it from their settings class. Sleep = network dormant once the body rests, woken by any write (FIX-5) or a
// physics wake. LowRate = never dormant, a low update rate while at rest (the per-class fallback of D2). The host only.
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AwakenNetRestComponent.generated.h"

class UPrimitiveComponent;

UENUM(BlueprintType)
enum class E_NetRestMode : uint8{
    Sleep,     // dormant once at rest (D2 default)
    LowRate    // never dormant: a low rate at rest
};

UCLASS(ClassGroup = (Net), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UAwakenNetRestComponent : public UActorComponent{
    GENERATED_BODY()
public:
    UAwakenNetRestComponent();

    /** Call once on the host (BeginPlay). movingHz: rate while moving. restHz: rate at rest in LowRate mode. cullDistanceCm: 0 = keep the actor's.
     *  watchPhysics: follow the root body's sleep and wake events (loose items); false = the owner reports rest itself (corpses, bags). */
    void configure(E_NetRestMode inMode, float movingHz, float restHz, float cullDistanceCm, bool watchPhysics);

    /** The owner came to rest (or was placed and does not move). */
    void notifyRested();
    /** The owner moves again, or is about to change a replicated value. */
    void notifyMoving();

    E_NetRestMode getMode() const{
        return mode;
    }

protected:
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

private:
    UFUNCTION()
    void onBodySleep(UPrimitiveComponent* sleepingComponent, FName boneName);
    UFUNCTION()
    void onBodyWake(UPrimitiveComponent* wakingComponent, FName boneName);

    E_NetRestMode mode = E_NetRestMode::Sleep;
    float movingRate = 10.0f;
    float restRate = 2.0f;
    bool isResting = false;
    FTimerHandle restTimer;
    TWeakObjectPtr<UPrimitiveComponent> watchedBody;
};
