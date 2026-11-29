#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "AudioFramework/01Structs/S_AudioFramework.h"
#include "DA_VoicePool.generated.h"

class USoundAttenuation;
class USoundConcurrency;

// A pool of voice lines under one tag, for example barks of one wolf or the lines of one speaker (Doc R09 3.7, Step 4).
// Also the carrier of a dialogue line: a pool with exactly one line is a fixed line (Doc R11 4.2).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_VoicePool : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(Categories="Audio.Voice"))
    FGameplayTag voiceTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<FS_VoiceLine> lines;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<USoundAttenuation> attenuation;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<USoundConcurrency> concurrency;

    static FPrimaryAssetType getAssetType();
    static FPrimaryAssetId makeAssetId(const FGameplayTag& tag);

    // The check Doc R11 asks for: loads the pool and says whether it holds exactly one line. False when the
    // pool does not exist. Dialogue calls it from its data check, so a node cannot point at a random pool.
    static bool hasExactlyOneLine(const FGameplayTag& voiceTag);

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};
