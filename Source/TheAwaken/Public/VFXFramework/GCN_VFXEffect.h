#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "GameplayTagContainer.h"
#include "GCN_VFXEffect.generated.h"

UCLASS()
class THEAWAKEN_API UGCN_VFXEffect : public UGameplayCueNotify_Static{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX", meta=(Categories="VFX.Effect"))
    FGameplayTag effectTag;

    // On: the effect attaches to the cue's target. Off: it plays where the cue happened.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    bool attachToTarget = true;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    FName socket;

    virtual bool OnExecute_Implementation(AActor* myTarget, const FGameplayCueParameters& parameters) const override;
};
