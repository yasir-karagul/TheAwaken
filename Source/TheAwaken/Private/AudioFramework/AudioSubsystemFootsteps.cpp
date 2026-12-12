#include "AudioFramework/AudioSubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "GameFrameworkClassTable/RelevanceSubsystem.h"

#include "AudioFramework/DA_AudioTuning.h"
#include "AudioFramework/DA_SurfaceMap.h"
#include "AudioFramework/02Tags/T_AudioFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/WaterRegistrySubsystem.h"
#include "WeatherFramework/WeatherSubsystem.h"

#include "CollisionQueryParams.h"
#include "Engine/EngineTypes.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

// Footsteps and surfaces (Step 10). Called by UAnimNotify_AwakenFootstep on every machine for every character it draws,
// so other players' footsteps need no network event. A sound only: never a noise event for the AI (Doc R09 3.1).

const FS_FootstepRow* UAudioSubsystem::findFootstepRow(const FGameplayTag& stateTag, const FGameplayTag& surfaceTag) const{
    const FS_FootstepRow* const* row = footstepRows.Find(TPair<FGameplayTag, FGameplayTag>(stateTag, surfaceTag));
    return row != nullptr ? *row : nullptr;
}

FGameplayTag UAudioSubsystem::resolveSurface(AActor* walker, const FVector& footLocation) const{
    const UWorld* world = getAudioWorld();
    if(world == nullptr){
        return surfaceMapAsset != nullptr ? surfaceMapAsset->defaultSurface : FGameplayTag();
    }

    // 1. Water under the foot. A swim is a state tag on the notify, not a surface.
    const UWaterRegistrySubsystem* water = UWaterRegistrySubsystem::get(world);
    if(water != nullptr && water->isLocationInWater(footLocation)){
        return water->isFrozenWalkable(footLocation) ? T_Audio_Surface_Ice.GetTag() : T_Audio_Surface_ShallowWater.GetTag();
    }

    const FS_SurfaceEntry* entry = nullptr;
    if(surfaceMapAsset != nullptr && tuning != nullptr){
        // 2. The physical material. A building piece carries its own material, so a wood floor sounds like wood.
        // FIX-21: a walking character already knows its floor (the movement component's floor hit). The trace is only the fallback.
        const ACharacter* character = Cast<ACharacter>(walker);
        const UCharacterMovementComponent* movement = character != nullptr ? character->GetCharacterMovement() : nullptr;
        if(movement != nullptr && movement->CurrentFloor.IsWalkableFloor() && movement->CurrentFloor.HitResult.PhysMaterial.IsValid()){
            entry = surfaceMapAsset->findEntry(movement->CurrentFloor.HitResult.PhysMaterial.Get());
        }
    }
    if(entry == nullptr && surfaceMapAsset != nullptr && tuning != nullptr){
        FHitResult hit;
        FCollisionQueryParams params(SCENE_QUERY_STAT(AudioFootstep), false, walker);
        params.bReturnPhysicalMaterial = true;
        const FVector end = footLocation - FVector(0.0, 0.0, tuning->footstepTraceLength);
        if(world->LineTraceSingleByChannel(hit, footLocation, end, ECC_Visibility, params)){
            entry = surfaceMapAsset->findEntry(hit.PhysMaterial.Get());
        }
    }

    // 3. Snow covers ground that is flagged for it, once the snow level is high enough.
    if(entry != nullptr){
        if(entry->isCoveredBySnow && tuning != nullptr){
            const UWeatherSubsystem* weather = UWeatherSubsystem::get(world);
            if(weather != nullptr && weather->getSnowLevel() > tuning->snowLevelThreshold){
                return T_Audio_Surface_Snow.GetTag();
            }
        }
        return entry->surfaceTag;
    }

    // 4. Fallback: no hit or no entry.
    return surfaceMapAsset != nullptr ? surfaceMapAsset->defaultSurface : FGameplayTag();
}

FS_AudioResult UAudioSubsystem::playFootstep(FGameplayTag stateTag, AActor* walker, FVector footLocation){
    // FIX-21 (OPT-AUD-001): gate first. A far character (D6 tier, FIX-10: any registered player, AI or corpse) or a step nobody can hear
    // does no water scan, no trace and no spawn attempt.
    if(!URelevanceSubsystem::areFootstepsAllowed(walker)){
        return FS_AudioResult();
    }
    if(tuning != nullptr && tuning->footstepMaxDistanceCm > 0.0f){
        const UWorld* world = getAudioWorld();
        const APlayerController* localController = world != nullptr ? world->GetFirstPlayerController() : nullptr;
        if(localController != nullptr && localController->PlayerCameraManager != nullptr
            && FVector::DistSquared(localController->PlayerCameraManager->GetCameraLocation(), footLocation) > FMath::Square(tuning->footstepMaxDistanceCm)){
            return FS_AudioResult();
        }
    }
    const FGameplayTag surface = resolveSurface(walker, footLocation);
    const FS_FootstepRow* row = findFootstepRow(stateTag, surface);
    if(row == nullptr){
        return FS_AudioResult();   // no row means no sound, and it is content's job to add one
    }
    return playSoundAtLocation(row->soundTag, footLocation, T_Audio_Source_World, row->magnitude);
}
