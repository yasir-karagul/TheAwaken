#include "VFXFramework/GCN_VFXEffect.h"

#include "Engine/World.h"
#include "VFXFramework/02Tags/T_VFXFramework.h"
#include "VFXFramework/VFXSubsystem.h"

bool UGCN_VFXEffect::OnExecute_Implementation(AActor* myTarget, const FGameplayCueParameters& parameters) const{
    if(myTarget == nullptr){
        return false;
    }

    UWorld* world = myTarget->GetWorld();
    UVFXSubsystem* vfx = world != nullptr ? world->GetSubsystem<UVFXSubsystem>() : nullptr;
    if(vfx == nullptr){
        return false;
    }

    if(attachToTarget){
        vfx->requestEffect(effectTag, FTransform::Identity, myTarget, socket, T_VFX_Source_Ability, nullptr);
    }else{
        const FVector location = parameters.Location.IsNearlyZero() ? myTarget->GetActorLocation() : FVector(parameters.Location);
        vfx->requestEffect(effectTag, FTransform(location), nullptr, NAME_None, T_VFX_Source_Ability, nullptr);
    }

    return true;
}
