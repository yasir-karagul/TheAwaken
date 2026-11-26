#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UIHUDSettingsFramework/00Enums/E_UIHUDSettingsFramework.h"
#include "UIHUDSettingsFramework/01Structs/S_UIHUDSettingsFramework.h"
#include "DA_UIConfig.generated.h"

class UGameLayoutWidget;
class UHUDRootWidget;
class UPlayerNameTagWidget;
class UInputMappingContext;
class UInputAction;

// Every UI tuning number ("Numbers are data"). All values are starting data, tuned later (Doc00 2.7).
UCLASS(BlueprintType)
class THEAWAKEN_API UDA_UIConfig : public UPrimaryDataAsset{
    GENERATED_BODY()

public:
    UDA_UIConfig();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout")
    TSoftClassPtr<UGameLayoutWidget> layoutClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Layout")
    TSoftClassPtr<UHUDRootWidget> hudRootClass;

    // ---- Input (Step 5.2) ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
    TMap<E_UIInputMode, FS_UIModeContexts> contextsByMode;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
    TArray<TSoftObjectPtr<UInputMappingContext>> alwaysOnContexts;

    // The context that holds the fixed actions (IMC_UIGlobal: Pause, UI Back, UI navigation).
    // Added for the reserved-key rule of the Controls subsystem (Step 13.9, D-25).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
    TSoftObjectPtr<UInputMappingContext> globalContext;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
    int32 mappingContextPriority = 10;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
    TSoftObjectPtr<UInputAction> pauseAction;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
    TSoftObjectPtr<UInputAction> openBagAction;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
    TSoftObjectPtr<UInputAction> openMapAction;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
    TSoftObjectPtr<UInputAction> chatAction;

    // ---- Notices (B17 3.8) ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Notices")
    int32 noticeQueueLength = 8;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Notices")
    float noticeSeconds = 2.5f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Notices")
    float noticeMergeWindowSeconds = 0.5f;

    // Default: SaveFailed 0, Refusal 1, WorldOlderThanCharacter 2, ItemDidNotFit 3, Unlocked 4, SaveSucceeded 5.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Notices")
    TMap<E_UINoticeKind, int32> noticeOrderByKind;

    // ---- HUD (B17 3.4) ----
    // 5000 cm is the confirmed 50 m.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="HUD")
    float nameVisibleDistanceCentimeters = 5000.0f;

    // How often the name tag tracker runs (PROPOSED, a short low-rate timer, Doc02 5).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="HUD")
    float nameTrackerIntervalSeconds = 0.1f;

    // Height above the actor origin where a name tag is anchored (PROPOSED).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="HUD")
    float nameTagHeightCentimeters = 120.0f;

    // The widget shown above another player (WBP_PlayerNameTag). Added so the tracker needs no hard asset path.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="HUD")
    TSoftClassPtr<UPlayerNameTagWidget> nameTagClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="HUD")
    float chatBoxFadeSeconds = 6.0f;

    // The lower limit of the screen effect intensity setting, above zero (B17 3.13, S7-F27, D12).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Settings")
    float screenEffectIntensityMinimum = 0.25f;

    // ---- Where the bag can open (B17 3.6). PROPOSED starting values, tuned later ----
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bag")
    TArray<float> bagWaterProbeForwardCentimeters;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bag")
    float bagDropAheadDistanceCentimeters = 120.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bag")
    float bagDropDepthCentimeters = 200.0f;

    // The locomotion states that block opening the bag (Doc R07 owns the states).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Bag")
    TArray<FGameplayTag> bagBlockedLocomotionStates;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
