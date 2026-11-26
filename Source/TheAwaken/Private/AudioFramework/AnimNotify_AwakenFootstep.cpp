#include "AudioFramework/AnimNotify_AwakenFootstep.h"
#include "AudioFramework/AudioSubsystem.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"

void UAnimNotify_AwakenFootstep::Notify(USkeletalMeshComponent* meshComponent, UAnimSequenceBase* animation, const FAnimNotifyEventReference& eventReference){
    Super::Notify(meshComponent, animation, eventReference);
    const UWorld* world = meshComponent != nullptr ? meshComponent->GetWorld() : nullptr;
    if(world == nullptr || !world->IsGameWorld()){
        return;   // the editor's animation preview plays no game sound
    }
    UAudioSubsystem* audio = UAudioSubsystem::get(world);
    if(audio == nullptr){
        return;   // a dedicated server
    }
    audio->playFootstep(stateTag, meshComponent->GetOwner(), meshComponent->GetSocketLocation(footBone));
}

FString UAnimNotify_AwakenFootstep::GetNotifyName_Implementation() const{
    return stateTag.IsValid() ? FString::Printf(TEXT("Awaken Footstep: %s"), *stateTag.ToString()) : FString(TEXT("Awaken Footstep"));
}
