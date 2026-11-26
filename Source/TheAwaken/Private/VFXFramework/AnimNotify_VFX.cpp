#include "VFXFramework/AnimNotify_VFX.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "VFXFramework/02Tags/T_VFXFramework.h"
#include "VFXFramework/VFXSubsystem.h"

UAnimNotify_VFX::UAnimNotify_VFX(){
    sourceTag = T_VFX_Source_Animation;
}

void UAnimNotify_VFX::Notify(USkeletalMeshComponent* meshComponent, UAnimSequenceBase* animation, const FAnimNotifyEventReference& eventReference){
    Super::Notify(meshComponent, animation, eventReference);

    if(meshComponent == nullptr){
        return;
    }

    UWorld* world = meshComponent->GetWorld();
    UVFXSubsystem* vfx = world != nullptr ? world->GetSubsystem<UVFXSubsystem>() : nullptr;
    if(vfx == nullptr){
        // The animation editor preview has no VFX subsystem. Nothing to do.
        return;
    }

    // One-shot, no owner: it removes itself when it finishes.
    vfx->requestEffect(effectTag, FTransform(locationOffset), meshComponent->GetOwner(), socket, sourceTag, nullptr);
}

FString UAnimNotify_VFX::GetNotifyName_Implementation() const{
    return effectTag.IsValid() ? effectTag.ToString() : TEXT("VFX");
}
