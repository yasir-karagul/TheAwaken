#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "DA_CinematicScene.generated.h"

class ULevelSequence;

// One authored scene (Doc R17 4). Runtime state is never stored here (Doc02 12).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_CinematicScene : public UPrimaryDataAsset{
    GENERATED_BODY()
public:
    // The key. The primary asset name is this tag's string, so the asset file name does not matter.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(Categories="Cinematic.Scene"))
    FGameplayTag sceneTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<ULevelSequence> levelSequence;

    // Stored only. No skip input exists (Doc R17 3.6, Index A87).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool skippable = false;

    // Optional. Doc R09 reads it when it exists.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag musicStateTag;

    // The authored length. The host safety limit is lengthSeconds + safetyMarginSeconds (Doc R17 3.2 d).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.1", Units="s"))
    float lengthSeconds = 10.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", Units="s"))
    float safetyMarginSeconds = 5.0f;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
    static FPrimaryAssetId makeAssetId(const FGameplayTag& tag);

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};
