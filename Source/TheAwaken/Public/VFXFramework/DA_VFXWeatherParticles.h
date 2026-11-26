#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "WeatherFramework/00Enums/E_WeatherFramework.h"
#include "DA_VFXWeatherParticles.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_VFXWeatherParticles : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    static FPrimaryAssetType getPrimaryAssetType();

    // The Persistent effect the local player sees for each weather type.
    // A weather type with no entry has no effect (clear sky).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    TMap<E_WeatherType, FGameplayTag> effectByWeather;

    // The lightning bolt effect (a Temporary effect).
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX", meta=(Categories="VFX.Effect"))
    FGameplayTag lightningEffectTag;

    // Niagara user parameters that receive the values.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    FName strengthParameter = FName(TEXT("Strength"));

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    FName shelterParameter = FName(TEXT("Shelter"));

    // How often the effect is checked and its parameters pushed. A starting value, tune in data.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    float updateIntervalSeconds = 0.5f;

    // Offset from the pawn's attach point, in the attach component's space. A starting value of zero, tune in data.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="VFX")
    FVector attachOffset = FVector::ZeroVector;

    FGameplayTag getEffectTag(E_WeatherType weatherType) const;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& context) const override;
#endif
};
