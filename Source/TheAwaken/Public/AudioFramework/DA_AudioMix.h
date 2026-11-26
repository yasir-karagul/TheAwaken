#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "DA_AudioMix.generated.h"

class USoundMix;

// One temporary mix (Doc R09 3.5, Step 4): the tag, the engine sound mix and the priority.
// Of all active mixes the highest priority wins; a lower one is not mixed in (Step 7).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_AudioMix : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(Categories="Audio.Mix"))
    FGameplayTag mixTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<USoundMix> soundMix;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 priority = 0;

    static FPrimaryAssetType getAssetType();
    static FPrimaryAssetId makeAssetId(const FGameplayTag& tag);

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};
