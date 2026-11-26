#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "AudioFramework/00Enums/E_AudioFramework.h"
#include "AudioFramework/01Structs/S_AudioFramework.h"
#include "DA_MusicRules.generated.h"

// Which track plays for which state, and the thresholds that move the state (Doc R09 3.8, Step 4, Step 13).
// One asset for the whole game, named in UDA_AudioTuning::musicRules.
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_MusicRules : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<FS_MusicRule> rules;

    // The least time a state is kept before the director may leave it for a calmer or other non-scene state.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TMap<E_MusicState, float> minHoldSeconds;

    // The danger value that enters a state, and the lower one that leaves it again (the hysteresis, Step 13).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", ClampMax="1.0"))
    float tensionEnter = 0.3f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", ClampMax="1.0"))
    float tensionExit = 0.2f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", ClampMax="1.0"))
    float combatEnter = 0.7f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", ClampMax="1.0"))
    float combatExit = 0.5f;

    // Locations that count as Tension on their own (a cave, a dark forest).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTagContainer tensionLocations;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<FS_MusicStinger> stingers;

    // How long a hard silence fades the current track out.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.0", Units="s"))
    float silenceFadeSeconds = 2.0f;

    static FPrimaryAssetType getAssetType();
    static FPrimaryAssetId makeAssetId(const FName& name);
    static const UDA_MusicRules* get();

    // The most specific rule of a state that matches the context, or null. A default rule has no condition.
    const FS_MusicRule* findRule(E_MusicState state, const FS_MusicContext& context) const;

    // The track and the fade of that rule. Empty track and 0 when no rule matches.
    TSoftObjectPtr<USoundBase> getTrack(E_MusicState state, const FS_MusicContext& context) const;
    float getFadeSeconds(E_MusicState state, const FS_MusicContext& context) const;

    float getMinHoldSeconds(E_MusicState state) const;
    bool isTensionLocation(const FGameplayTag& locationTag) const;
    const FS_MusicStinger* findStinger(const FGameplayTag& stingerTag) const;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};
