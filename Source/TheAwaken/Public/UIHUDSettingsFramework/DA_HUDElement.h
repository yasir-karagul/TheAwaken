#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UIHUDSettingsFramework/00Enums/E_UIHUDSettingsFramework.h"
#include "DA_HUDElement.generated.h"

class UHUDElementWidget;

// One asset per HUD element (B17 3.14).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_HUDElement : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag elementTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftClassPtr<UHUDElementWidget> widgetClass;

    // The message tag that feeds it. A query-fed element leaves it empty.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag feedMessageTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    E_HUDVisibilityRule visibilityRule = E_HUDVisibilityRule::Always;

    // Lower numbers are created first (they sit first in the panel).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 priority = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool hiddenByHideHudSetting = true;

    // GUIDE CHOICE (PROPOSED): hunger and thirst hide when a Peaceful switch turns the meter off.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag hideWhenMeterOffTag;

    // The warning state (D-74, PROPOSED values). Data, so no widget decides a number (Doc00 2.7).
    // warningFraction: health, stamina and armor wear warn at or below this fraction (0 = never warns).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    float warningFraction = 0.0f;

    // warningTier: hunger and thirst warn at this tier or worse (-1 = never warns).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 warningTier = -1;

    // The two warning rules, kept beside their numbers so they can be tested without a world (UITests).
    bool warnsAtFraction(float current, float maximum) const;
    bool warnsAtTier(int32 tier) const;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
