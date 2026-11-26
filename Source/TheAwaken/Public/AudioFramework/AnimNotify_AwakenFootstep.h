#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "GameplayTagContainer.h"
#include "AnimNotify_AwakenFootstep.generated.h"

// The animator puts "Awaken Footstep" on the foot-down frames of each animation and sets the state tag there, so Audio
// needs no locomotion message and no dependency on R07 at all (Doc R09 3.6, Step 10).
UCLASS(meta = (DisplayName = "Awaken Footstep"))
class THEAWAKEN_API UAnimNotify_AwakenFootstep : public UAnimNotify{
    GENERATED_BODY()

public:
    // The state this animation plays in. A row of DT_Footsteps has the same tag.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag stateTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FName footBone = TEXT("foot_l");

    virtual void Notify(USkeletalMeshComponent* meshComponent, UAnimSequenceBase* animation, const FAnimNotifyEventReference& eventReference) override;
    virtual FString GetNotifyName_Implementation() const override;
};
