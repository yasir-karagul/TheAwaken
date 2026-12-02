#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "GCN_ActionAnimation.generated.h"

// R07 Step 12 item 7: one generic cue notify for GameplayCue.Action.Dodge / Block / WeaponCharge / Reload. It finds the AnimInstance of
// the cue target and asks it to play; it decides nothing. Make one Blueprint child per cue tag (GameplayCueTag set in the Blueprint).
UCLASS(Blueprintable)
class THEAWAKEN_API UGCN_ActionAnimation : public UGameplayCueNotify_Static{
    GENERATED_BODY()

public:
    virtual bool OnActive_Implementation(AActor* target, const FGameplayCueParameters& parameters) const override;
    virtual bool OnRemove_Implementation(AActor* target, const FGameplayCueParameters& parameters) const override;

protected:
    void forward(AActor* target, bool isActive) const;
};
