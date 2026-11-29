#include "AudioFramework/AudioListenerComponent.h"

#include "AudioFramework/AudioSubsystem.h"
#include "AudioFramework/DA_AudioTuning.h"
#include "AudioFramework/02Tags/T_AudioFramework.h"
#include "AudioFramework/03Interfaces/BPI_AudioDangerSource.h"
#include "CosmeticEventsEnvironmentPresentationFramework/WaterRegistrySubsystem.h"
#include "GameFrameworkClassTable/AwakenCharacter.h"
#include "WeatherFramework/ShelterComponent.h"

#include "CollisionQueryParams.h"
#include "Engine/EngineTypes.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

UAudioListenerComponent::UAudioListenerComponent(){
    PrimaryComponentTick.bCanEverTick = false;   // one timer, no tick (Doc02 5)
}

void UAudioListenerComponent::BeginPlay(){
    Super::BeginPlay();
    UAudioSubsystem* audio = UAudioSubsystem::get(this);
    if(audio == nullptr){
        return;
    }
    audio->attachListener(this);
    const UDA_AudioTuning* tuning = audio->getTuning();
    const float period = tuning != nullptr ? tuning->listenerSampleSeconds : 0.5f;
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().SetTimer(sampleTimer, this, &UAudioListenerComponent::sample, FMath::Max(period, 0.05f), true);
    }
}

void UAudioListenerComponent::EndPlay(const EEndPlayReason::Type endPlayReason){
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(sampleTimer);
    }
    UAudioSubsystem* audio = UAudioSubsystem::get(this);
    if(audio != nullptr){
        for(const TPair<FGameplayTag, FS_SoundHandle>& pair : heldMixes){
            audio->popMix(pair.Value);
        }
        audio->detachListener(this);
    }
    heldMixes.Reset();
    Super::EndPlay(endPlayReason);
}

FVector UAudioListenerComponent::getViewLocation() const{
    const APlayerController* controller = Cast<APlayerController>(GetOwner());
    if(controller == nullptr){
        return FVector::ZeroVector;
    }
    FVector location = FVector::ZeroVector;
    FRotator rotation = FRotator::ZeroRotator;
    controller->GetPlayerViewPoint(location, rotation);
    return location;
}

void UAudioListenerComponent::setMixState(const FGameplayTag& mixTag, bool isActive){
    UAudioSubsystem* audio = UAudioSubsystem::get(this);
    if(audio == nullptr){
        return;
    }
    const bool isHeld = heldMixes.Contains(mixTag);
    if(isActive && !isHeld){
        const FS_SoundHandle handle = audio->pushMix(mixTag, TEXT("Listener"));
        if(handle.isValid()){
            heldMixes.Add(mixTag, handle);
        }
    }else if(!isActive && isHeld){
        audio->popMix(heldMixes[mixTag]);
        heldMixes.Remove(mixTag);
    }
}

float UAudioListenerComponent::computeDangerScore(const TArray<FS_DangerSample>& samples, float fullScore, float awareFactor){
    float sum = 0.0f;
    for(const FS_DangerSample& sample : samples){
        switch(sample.level){
            case E_AudioDangerLevel::Fighting:
                sum += sample.weight;
                break;
            case E_AudioDangerLevel::Aware:
                sum += sample.weight * awareFactor;
                break;
            default:
                break;   // Idle adds nothing
        }
    }
    return FMath::Clamp(sum / FMath::Max(fullScore, KINDA_SMALL_NUMBER), 0.0f, 1.0f);
}

void UAudioListenerComponent::setForcedDanger(TOptional<float> value){
    forcedDanger = value;   // an optional, so 'not forced' is not a magic number
    if(value.IsSet()){
        danger = FMath::Clamp(value.GetValue(), 0.0f, 1.0f);
    }
}

void UAudioListenerComponent::sample(){
    const AController* controller = Cast<AController>(GetOwner());
    APawn* pawn = controller != nullptr ? controller->GetPawn() : nullptr;
    if(pawn == nullptr){
        return;   // between lives: keep the last values and the held mixes
    }
    sampleShelter(pawn);
    sampleDanger(pawn);
    sampleWater(pawn);
    sampleZones(pawn->GetActorLocation());
}

void UAudioListenerComponent::sampleShelter(APawn* pawn){
    const AAwakenCharacter* character = Cast<AAwakenCharacter>(pawn);
    const UShelterComponent* component = character != nullptr ? character->getShelter() : nullptr;
    UAudioSubsystem* audio = UAudioSubsystem::get(this);
    const UDA_AudioTuning* tuning = audio != nullptr ? audio->getTuning() : nullptr;
    if(component == nullptr || tuning == nullptr){
        return;
    }
    shelter = component->getShelterState().shelterValue;   // the spec's GetLocalShelter()
    audio->setAmbienceInput(E_AmbienceInput::Shelter, shelter);
    const bool isHeld = heldMixes.Contains(T_Audio_Mix_Sheltered);
    // Two thresholds, so standing on the edge of a roof does not flutter the mix.
    if(!isHeld && shelter >= tuning->shelteredEnter){
        setMixState(T_Audio_Mix_Sheltered, true);
    }else if(isHeld && shelter <= tuning->shelteredExit){
        setMixState(T_Audio_Mix_Sheltered, false);
    }
}

void UAudioListenerComponent::sampleDanger(APawn* pawn){
    if(forcedDanger.IsSet()){
        danger = FMath::Clamp(forcedDanger.GetValue(), 0.0f, 1.0f);
        return;
    }
    UAudioSubsystem* audio = UAudioSubsystem::get(this);
    const UDA_AudioTuning* tuning = audio != nullptr ? audio->getTuning() : nullptr;
    UWorld* world = GetWorld();
    if(tuning == nullptr || world == nullptr){
        return;
    }

    // One sphere overlap of radius dangerRadius around the pawn, on the pawn channel. Enemies never register with Audio.
    TArray<FOverlapResult> overlaps;
    FCollisionQueryParams params(SCENE_QUERY_STAT(AudioDanger), false, pawn);
    world->OverlapMultiByObjectType(overlaps, pawn->GetActorLocation(), FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeSphere(tuning->dangerRadius), params);

    TArray<FS_DangerSample> samples;
    TSet<const AActor*> seen;
    for(const FOverlapResult& overlap : overlaps){
        const AActor* actor = overlap.GetActor();
        if(actor == nullptr || seen.Contains(actor) || !actor->GetClass()->ImplementsInterface(UBPI_AudioDangerSource::StaticClass())){
            continue;
        }
        seen.Add(actor);
        FS_DangerSample sample;
        sample.level = IBPI_AudioDangerSource::Execute_getDangerLevel(actor);
        const float weight = IBPI_AudioDangerSource::Execute_getDangerWeight(actor);
        sample.weight = weight > 0.0f ? weight : 1.0f;   // 0 or less means "use 1"
        sample.distance = static_cast<float>(FVector::Dist(actor->GetActorLocation(), pawn->GetActorLocation()));
        samples.Add(sample);
    }
    const float score = computeDangerScore(samples, tuning->fullScore, tuning->awareFactor);

    // The gate opens at dangerEnter and closes below dangerExit. The value rises at once and may fall only after
    // dangerHoldUntil (now plus dangerHoldSeconds each time the score is above dangerExit), so a fight that pauses for
    // a second does not drop the music.
    const double now = FPlatformTime::Seconds();
    if(!isDangerActive && score >= tuning->dangerEnter){
        isDangerActive = true;
    }
    if(!isDangerActive){
        danger = 0.0f;
        return;
    }
    if(score > tuning->dangerExit){
        dangerHoldUntil = now + tuning->dangerHoldSeconds;
    }
    if(score >= danger || now >= dangerHoldUntil){
        danger = score;
    }
    if(danger <= tuning->dangerExit && now >= dangerHoldUntil){
        isDangerActive = false;
        danger = 0.0f;
    }
}

// Reports 1 to the ambience when the pawn stands in water, else 0. The registry has no distance query today, so
// nearness to a shore is handled by placing an AAudioZone around the shore (Step 12). If the designer wants a distance,
// ask the B21 owner for getDistanceToNearestWater.
void UAudioListenerComponent::sampleWater(APawn* pawn){
    UAudioSubsystem* audio = UAudioSubsystem::get(this);
    const UWaterRegistrySubsystem* water = UWaterRegistrySubsystem::get(this);
    if(audio == nullptr || water == nullptr){
        return;
    }
    audio->setAmbienceInput(E_AmbienceInput::WaterCloseness, water->isLocationInWater(pawn->GetActorLocation()) ? 1.0f : 0.0f);
}

void UAudioListenerComponent::sampleZones(const FVector& location){
    if(UAudioSubsystem* audio = UAudioSubsystem::get(this)){
        audio->sampleAmbience(location);   // the zone under the listener, pending beds, the weather strength
    }
}