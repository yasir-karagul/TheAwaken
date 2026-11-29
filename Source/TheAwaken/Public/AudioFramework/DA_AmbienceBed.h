#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "AudioFramework/01Structs/S_AudioFramework.h"
#include "DA_AmbienceBed.generated.h"

class USoundBase;

// A looping ambience bed: one looping MetaSound and the inputs it listens to (Doc R09 3.9, Step 4, Step 12).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_AmbienceBed : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag bedTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<USoundBase> loop;

    // Which input of the game drives which parameter of the MetaSound.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<FS_AmbienceBinding> bindings;

    // The fade when this bed starts and when it stops. 0 uses the blend time of the zone or the weather in the tuning asset.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", Units="s"))
    float blendSeconds = 0.0f;

    static FPrimaryAssetType getAssetType();
    static FPrimaryAssetId makeAssetId(const FGameplayTag& tag);

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};
