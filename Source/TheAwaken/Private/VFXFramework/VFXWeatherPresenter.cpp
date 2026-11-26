#include "VFXFramework/VFXWeatherPresenter.h"

#include "Engine/AssetManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "VFXFramework/02Tags/T_VFXFramework.h"
#include "VFXFramework/DA_VFXWeatherParticles.h"
#include "VFXFramework/VFXLog.h"
#include "VFXFramework/VFXSubsystem.h"

#include "WeatherFramework/00Enums/E_WeatherFramework.h"
#include "WeatherFramework/01Structs/S_WeatherFramework.h"
#include "WeatherFramework/02Tags/T_WeatherFramework.h"
#include "WeatherFramework/ShelterComponent.h"
#include "WeatherFramework/WeatherSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"

bool UVFXWeatherPresenter::ShouldCreateSubsystem(UObject* outer) const{
    if(!Super::ShouldCreateSubsystem(outer)){
        return false;
    }

    const UWorld* world = Cast<UWorld>(outer);
    return world != nullptr && world->IsGameWorld() && world->GetNetMode() != NM_DedicatedServer;
}

void UVFXWeatherPresenter::Initialize(FSubsystemCollectionBase& collection){
    Super::Initialize(collection);

    collection.InitializeDependency<UVFXSubsystem>();
    collection.InitializeDependency<UWeatherSubsystem>();

    loadParticles();
    if(particles == nullptr){
        UE_LOG(LogAwakenVFX, Warning, TEXT("No VFXWeatherParticles asset found. Weather effects and lightning are off. Register the VFXWeatherParticles asset type (Step 17d)."));
        return;
    }

    // Integration fix (INTEGRATION_CHANGES_Mohamed.md): no message router in a world without a game instance (bare test worlds); Get() would assert.
    if(!UGameplayMessageSubsystem::HasInstance(this)){
        return;
    }

    // Weather.Changed is raised on every machine from the replicated weather state (Doc B14),
    // so a player who joins later receives the current weather too.
    UGameplayMessageSubsystem& messages = UGameplayMessageSubsystem::Get(this);
    weatherListener = messages.RegisterListener<FS_WeatherChangedMessage>(T_Weather_Changed.GetTag(), this, &UVFXWeatherPresenter::onWeatherChanged);
    lightningListener = messages.RegisterListener<FS_LightningFlashMessage>(T_Environment_LightningFlash.GetTag(), this, &UVFXWeatherPresenter::onLightningFlash);

    // The weather may already be known when this world starts.
    refreshForWeather();
}

void UVFXWeatherPresenter::Deinitialize(){
    weatherListener.Unregister();
    lightningListener.Unregister();

    UWorld* world = GetWorld();
    if(world != nullptr){
        world->GetTimerManager().ClearTimer(updateTimer);

        UVFXSubsystem* vfx = world->GetSubsystem<UVFXSubsystem>();
        if(vfx != nullptr){
            vfx->destroyAllForSource(T_VFX_Source_Weather, this);
        }
    }

    particlesHandle.Reset();

    Super::Deinitialize();
}

void UVFXWeatherPresenter::loadParticles(){
    if(!UAssetManager::IsInitialized()){
        return;
    }

    UAssetManager& manager = UAssetManager::Get();

    TArray<FPrimaryAssetId> assetIds;
    manager.GetPrimaryAssetIdList(UDA_VFXWeatherParticles::getPrimaryAssetType(), assetIds);
    if(assetIds.Num() == 0){
        return;
    }

    if(assetIds.Num() > 1){
        UE_LOG(LogAwakenVFX, Warning, TEXT("More than one VFXWeatherParticles asset exists. Using %s."), *assetIds[0].PrimaryAssetName.ToString());
    }

    particlesHandle = manager.LoadPrimaryAsset(assetIds[0]);
    if(particlesHandle.IsValid()){
        particlesHandle->WaitUntilComplete();
    }

    particles = manager.GetPrimaryAssetObject<UDA_VFXWeatherParticles>(assetIds[0]);
}

void UVFXWeatherPresenter::onWeatherChanged(FGameplayTag channel, const FS_WeatherChangedMessage& changed){
    // The payload is not needed: the current weather is read from the Weather subsystem.
    refreshForWeather();
}

void UVFXWeatherPresenter::refreshForWeather(){
    UWorld* world = GetWorld();
    if(world == nullptr || particles == nullptr){
        return;
    }

    UVFXSubsystem* vfx = world->GetSubsystem<UVFXSubsystem>();
    UWeatherSubsystem* weather = world->GetSubsystem<UWeatherSubsystem>();
    if(vfx == nullptr || weather == nullptr){
        return;
    }

    const FGameplayTag newEffectTag = particles->getEffectTag(weather->getCurrentWeather());

    // The same effect is already playing (a new weather period of the same kind): keep it.
    // Restarting it would double the density while the old one fades out.
    if(newEffectTag.IsValid() && newEffectTag == currentEffectTag && vfx->isEffectActive(weatherHandle)){
        return;
    }

    // Remove only the weather effect this presenter started (owner = this).
    vfx->destroyAllForSource(T_VFX_Source_Weather, this);
    weatherHandle = FS_EffectHandle();
    currentEffectTag = newEffectTag;

    if(!currentEffectTag.IsValid()){
        // Clear sky: nothing to play, so the timer is not needed.
        world->GetTimerManager().ClearTimer(updateTimer);
        return;
    }

    world->GetTimerManager().SetTimer(updateTimer, this, &UVFXWeatherPresenter::updateEffect, particles->updateIntervalSeconds, true);
    updateEffect();
}

void UVFXWeatherPresenter::updateEffect(){
    UWorld* world = GetWorld();
    if(world == nullptr || particles == nullptr || !currentEffectTag.IsValid()){
        return;
    }

    UVFXSubsystem* vfx = world->GetSubsystem<UVFXSubsystem>();
    UWeatherSubsystem* weather = world->GetSubsystem<UWeatherSubsystem>();
    APawn* pawn = UGameplayStatics::GetPlayerPawn(world, 0);
    if(vfx == nullptr || weather == nullptr || pawn == nullptr){
        return;
    }

    // Starts the effect, or starts it again on a new pawn after a respawn or a stream-in.
    if(!vfx->isEffectActive(weatherHandle)){
        weatherHandle = vfx->requestEffect(currentEffectTag, FTransform(particles->attachOffset), pawn, NAME_None, T_VFX_Source_Weather, this);
        if(!weatherHandle.isValid()){
            return;
        }
    }

    vfx->setEffectFloat(weatherHandle, particles->strengthParameter, readStrength(*weather));
    vfx->setEffectFloat(weatherHandle, particles->shelterParameter, readLocalShelter(pawn));
}

void UVFXWeatherPresenter::onLightningFlash(FGameplayTag channel, const FS_LightningFlashMessage& flash){
    UWorld* world = GetWorld();
    if(world == nullptr || particles == nullptr || !particles->lightningEffectTag.IsValid()){
        return;
    }

    UVFXSubsystem* vfx = world->GetSubsystem<UVFXSubsystem>();
    APawn* pawn = UGameplayStatics::GetPlayerPawn(world, 0);
    if(vfx == nullptr || pawn == nullptr){
        return;
    }

    // The bolt is a one-shot at the direction and distance of the flash, local and not synchronised.
    // The distance is in centimetres (Unreal units).
    // ADAPT: confirm the field names direction and distance of FS_LightningFlashMessage.
    const FVector location = pawn->GetActorLocation() + flash.direction.GetSafeNormal() * flash.distance;
    vfx->requestEffect(particles->lightningEffectTag, FTransform(location), nullptr, NAME_None, T_VFX_Source_Weather, nullptr);
}

float UVFXWeatherPresenter::readStrength(UWeatherSubsystem& weather) const{
    // Rain and storm use the rain strength. Snow and blizzard use the snow strength (0 to 100, Doc B14 3.7).
    switch(weather.getCurrentWeather()){
        case E_WeatherType::Rain:
        case E_WeatherType::Storm:
            return weather.getRainStrength();
        case E_WeatherType::Snow:
        case E_WeatherType::Blizzard:
            return weather.getSnowStrength();
        default:
            return 0.0f;
    }
}

float UVFXWeatherPresenter::readLocalShelter(const APawn* pawn) const{
    // The local player's own shelter value, 0 to 1 (Doc B14 3.7). It is replicated to its owner only,
    // and the local pawn is that owner. The host reads its computed value.
    const UShelterComponent* shelter = pawn != nullptr ? pawn->FindComponentByClass<UShelterComponent>() : nullptr;
    return shelter != nullptr ? shelter->getShelterState().shelterValue : 0.0f;
}
