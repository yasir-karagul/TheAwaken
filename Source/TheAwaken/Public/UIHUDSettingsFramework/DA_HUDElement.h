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

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
