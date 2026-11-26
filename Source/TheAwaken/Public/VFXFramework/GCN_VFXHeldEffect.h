#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Actor.h"
#include "GameplayTagContainer.h"
#include "VFXFramework/01Structs/S_VFXFramework.h"
#include "GCN_VFXHeldEffect.generated.h"

UCLASS()
class THEAWAKEN_API AGCN_VFXHeldEffect : public AGameplayCueNotify_Actor{
    GENERATED_BODY()

public:
    // A Persistent effect.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX", meta=(Categories="VFX.Effect"))
    FGameplayTag effectTag;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    FName socket;

    virtual bool OnActive_Implementation(AActor* myTarget, const FGameplayCueParameters& parameters) override;
    virtual bool WhileActive_Implementation(AActor* myTarget, const FGameplayCueParameters& parameters) override;
    virtual bool OnRemove_Implementation(AActor* myTarget, const FGameplayCueParameters& parameters) override;
    virtual void EndPlay(const EEndPlayReason::Type endPlayReason) override;

private:
    void startEffect(AActor* myTarget);
    void stopEffect();

    FS_EffectHandle effectHandle;
};
