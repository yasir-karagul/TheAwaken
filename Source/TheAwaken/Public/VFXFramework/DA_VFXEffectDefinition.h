#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "VFXFramework/00Enums/E_VFXFramework.h"
#include "VFXFramework/01Structs/S_VFXFramework.h"
#include "DA_VFXEffectDefinition.generated.h"

class UNiagaraSystem;

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_VFXEffectDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    // The Asset Manager type name for every effect definition. Register it in Step 12.
    static FPrimaryAssetType getPrimaryAssetType();

    // The one leaf under VFX.Effect that callers use to ask for this effect.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX", meta=(Categories="VFX.Effect"))
    FGameplayTag effectTag;

    // Soft reference: the heavy asset is never loaded just because the definition is.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    TSoftObjectPtr<UNiagaraSystem> niagaraSystem;

    // Optional. A leaf under VFX.Category.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX", meta=(Categories="VFX.Category"))
    FGameplayTag category;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    E_EffectLifetimeMode lifetimeMode = E_EffectLifetimeMode::Temporary;

    // Used when the caller names no socket and the attach provider gives none.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    FName defaultSocket;

    // Inert hook (Doc R15 section 8). Nothing reads it yet. No budget is designed.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    FName budgetGroup;

    // PROPOSED addition: cosmetic events that play this effect (Part 2, Step 16). Temporary effects only.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    TArray<FS_VFXCosmeticTrigger> cosmeticTriggers;

    // PROPOSED addition: the Niagara user float that receives the cosmetic event's magnitude. None = ignore.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    FName magnitudeParameter;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
    // Editor only. Finds the definition that uses this tag by loading the definitions through the Asset Registry.
    // Used by the data checks. Null when no definition has the tag.
    static const UDA_VFXEffectDefinition* findDefinitionInEditor(const FGameplayTag& effectTag);

    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};
