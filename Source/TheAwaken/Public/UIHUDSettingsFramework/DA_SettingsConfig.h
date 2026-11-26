#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "UIHUDSettingsFramework/01Structs/S_UIHUDSettingsFramework.h"
#include "DA_SettingsConfig.generated.h"

class UMaterialInterface;

// One Primary Data Asset for what is NOT hard-coded graphics logic. It is reached from the
// Awaken > UI page (UAwakenUISettings::settingsConfig), so there is still one settings page (D-2).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_SettingsConfig : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    // FS_GraphicsPresetRow. A data reference (not a fixed asset path in the C++), so that
    // moving the asset cannot break applyPreset (GUIDE CHOICE).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<UDataTable> graphicsPresets;

    // The preset applied when the benchmark failed (Medium = 1).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 fallbackTier = 1;

    // The benchmark stops retrying after 2 attempts.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 maximumBenchmarkAttempts = 2;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<FS_SettingsValueRange> valueRanges;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    int32 confirmTimeoutSeconds = 10;

    // The post-process material of the display grade (Step 13.6): Brightness, Saturation, Contrast.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftObjectPtr<UMaterialInterface> displayGradeMaterial;

    // Action name to text key, for the Controls tab labels (Step 13.9).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TMap<FName, FName> actionTextKeys;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<float> hdrNitsSteps;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;

    const FS_SettingsValueRange* findRange(E_SettingsValue value) const;
};
