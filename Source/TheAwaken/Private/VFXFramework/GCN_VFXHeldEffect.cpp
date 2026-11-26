#include "VFXFramework/GCN_VFXHeldEffect.h"

#include "Engine/World.h"
#include "VFXFramework/02Tags/T_VFXFramework.h"
#include "VFXFramework/VFXSubsystem.h"

bool AGCN_VFXHeldEffect::OnActive_Implementation(AActor* myTarget, const FGameplayCueParameters& parameters){
    startEffect(myTarget);
    return true;
}

bool AGCN_VFXHeldEffect::WhileActive_Implementation(AActor* myTarget, const FGameplayCueParameters& parameters){
    // Also reached when this client becomes relevant while the cue is already active.
    startEffect(myTarget);
    return true;
}

bool AGCN_VFXHeldEffect::OnRemove_Implementation(AActor* myTarget, const FGameplayCueParameters& parameters){
    stopEffect();
    return true;
}

void AGCN_VFXHeldEffect::EndPlay(const EEndPlayReason::Type endPlayReason){
    // A cue actor that is destroyed without OnRemove must not leave its effect behind.
    stopEffect();

    Super::EndPlay(endPlayReason);
}

void AGCN_VFXHeldEffect::startEffect(AActor* myTarget){
    if(myTarget == nullptr){
        return;
    }

    UWorld* world = myTarget->GetWorld();
    UVFXSubsystem* vfx = world != nullptr ? world->GetSubsystem<UVFXSubsystem>() : nullptr;
    if(vfx == nullptr){
        return;
    }

    // Idempotent: OnActive and WhileActive can both arrive.
    if(vfx->isEffectActive(effectHandle)){
        return;
    }

    // This cue actor is the owner, so removing the cue removes exactly this effect.
    effectHandle = vfx->requestEffect(effectTag, FTransform::Identity, myTarget, socket, T_VFX_Source_Ability, this);
}

void AGCN_VFXHeldEffect::stopEffect(){
    UWorld* world = GetWorld();
    UVFXSubsystem* vfx = world != nullptr ? world->GetSubsystem<UVFXSubsystem>() : nullptr;
    if(vfx != nullptr){
        vfx->destroyAllForSource(T_VFX_Source_Ability, this);
    }

    effectHandle = FS_EffectHandle();
}
