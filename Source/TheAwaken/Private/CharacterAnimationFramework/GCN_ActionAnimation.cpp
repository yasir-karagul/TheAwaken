#include "CharacterAnimationFramework/GCN_ActionAnimation.h"
#include "CharacterAnimationFramework/AwakenAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerState.h"

bool UGCN_ActionAnimation::OnActive_Implementation(AActor* target, const FGameplayCueParameters& parameters) const{
    forward(target, true);
    return true;
}

bool UGCN_ActionAnimation::OnRemove_Implementation(AActor* target, const FGameplayCueParameters& parameters) const{
    forward(target, false);
    return true;
}

void UGCN_ActionAnimation::forward(AActor* target, bool isActive) const{
    // A player's ability system lives on the PlayerState (decision D5): the cue target may be the PlayerState.
    if(const APlayerState* playerState = Cast<APlayerState>(target)){
        target = playerState->GetPawn();
    }
    const ACharacter* character = Cast<ACharacter>(target);
    USkeletalMeshComponent* mesh = character != nullptr ? character->GetMesh() : nullptr;
    UAwakenAnimInstance* anim = mesh != nullptr ? Cast<UAwakenAnimInstance>(mesh->GetAnimInstance()) : nullptr;
    if(anim != nullptr){
        anim->playAbilityCue(GameplayCueTag, isActive);
    }
}
