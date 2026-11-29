#pragma once

#include "CoreMinimal.h"
#include "Engine/StreamableManager.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "VFXFramework/01Structs/S_VFXFramework.h"
#include "VFXWeatherPresenter.generated.h"

class APawn;
class UDA_VFXWeatherParticles;
class UWeatherSubsystem;
struct FS_LightningFlashMessage;
struct FS_WeatherChangedMessage;

UCLASS()
class THEAWAKEN_API UVFXWeatherPresenter : public UWorldSubsystem{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& collection) override;
    virtual void Deinitialize() override;

private:
    void loadParticles();
    void onWeatherChanged(FGameplayTag channel, const FS_WeatherChangedMessage& changed);
    void onLightningFlash(FGameplayTag channel, const FS_LightningFlashMessage& flash);
    void refreshForWeather();
    void updateEffect();
    float readStrength(UWeatherSubsystem& weather) const;
    float readLocalShelter(const APawn* pawn) const;

    UPROPERTY(Transient)
    TObjectPtr<UDA_VFXWeatherParticles> particles;

    TSharedPtr<FStreamableHandle> particlesHandle;
    FS_EffectHandle weatherHandle;
    FGameplayTag currentEffectTag;
    FTimerHandle updateTimer;
    FGameplayMessageListenerHandle weatherListener;
    FGameplayMessageListenerHandle lightningListener;
};
