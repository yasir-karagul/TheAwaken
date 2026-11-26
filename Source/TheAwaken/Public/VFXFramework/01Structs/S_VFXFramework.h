#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "VFXFramework/00Enums/E_VFXFramework.h"
#include "S_VFXFramework.generated.h"

class AActor;
class UNiagaraComponent;

// The handle a caller keeps. It is a ticket, not an owner: it never keeps the effect alive.
// An invalid handle (id 0) carries the reason tag when the request was refused (Doc02 section 6).
USTRUCT(BlueprintType)
struct FS_EffectHandle{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="VFX")
    int32 id = 0;

    UPROPERTY()
    TWeakObjectPtr<UNiagaraComponent> component;

    UPROPERTY(BlueprintReadOnly, Category="VFX")
    FGameplayTag failReason;

    bool isValid() const{
        return id != 0;
    }
};

// One cosmetic-channel trigger of an effect definition (Doc B21 A.4).
// "When this cosmetic event arrives, play this effect." Used by the bridge in Part 2, Step 16.
USTRUCT(BlueprintType)
struct FS_VFXCosmeticTrigger{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="VFX", meta=(Categories="Cosmetic.Event"))
    FGameplayTag eventTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="VFX", meta=(Categories="VFX.Source"))
    FGameplayTag sourceTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="VFX")
    bool attachToInstigator = false;
};

// The subsystem's own record of one running effect. A plain struct: it is never saved,
// never replicated and holds only weak pointers.
struct FS_ActiveEffect{
    int32 id = 0;
    TWeakObjectPtr<UNiagaraComponent> component;
    FGameplayTag effectTag;
    FGameplayTag sourceTag;
    TWeakObjectPtr<const UObject> owner;
    bool hasOwner = false;
    E_EffectLifetimeMode lifetimeMode = E_EffectLifetimeMode::Temporary;

    // The actor this effect is attached to, if any. The effect is removed when that actor ends play.
    TWeakObjectPtr<AActor> attachedActor;
};
