#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "AudioFramework/00Enums/E_AudioFramework.h"
#include "DA_SoundDefinition.generated.h"

class USoundAttenuation;
class USoundBase;
class USoundClass;
class USoundConcurrency;

// One sound of the game: the variants, the volume and pitch ranges, the class and the cooldown (Doc R09 3.3, Step 4).
// A Primary Data Asset, so the Asset Manager can find it by its tag and cook it (Doc02 19.8).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_SoundDefinition : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(Categories="Audio.Sound"))
    FGameplayTag soundTag;

    // The variants. The code picks one at random, never the same twice in a row.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<TSoftObjectPtr<USoundBase>> sounds;

    // The class every sound of this definition must have set on the sound asset itself. The data check compares them.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<USoundClass> soundClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<USoundAttenuation> attenuation;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<USoundConcurrency> concurrency;

    // Orders sounds when the engine voice limit is reached (Doc R09 3.11). Higher wins.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0"))
    float priority = 1.0f;

    // X is the lowest and Y the highest. The code picks a random value inside the range for every play.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FVector2D pitchRange = FVector2D(1.0, 1.0);

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FVector2D volumeRange = FVector2D(1.0, 1.0);

    // The least time between two plays of this sound, in seconds. 0 means no limit.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", Units="s"))
    float cooldownSeconds = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool isLooping = false;

    // What the Magnitude of a cosmetic event does. magnitudeOutput.X is the value at magnitude 0, .Y at magnitude 1.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    E_AudioMagnitudeUse magnitudeUse = E_AudioMagnitudeUse::None;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(EditCondition="magnitudeUse != E_AudioMagnitudeUse::None"))
    FVector2D magnitudeOutput = FVector2D(0.5, 1.0);

    // True for sets used all the time (footsteps, hits, UI): loaded at start. Area sets load with the area (Doc R09 3.11).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool preload = false;

    static FPrimaryAssetType getAssetType();
    static FPrimaryAssetId makeAssetId(const FGameplayTag& tag);

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};
