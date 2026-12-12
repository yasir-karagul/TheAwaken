#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "GameplayTagContainer.h"
#include "LoadingScreenFramework/01Structs/S_LoadingScreenFramework.h"
#include "AwakenLoadingSettings.generated.h"

class UDataTable;
class ULoadingCoverWidget;
class ULoadingBridgeWidget;
class ULoadingFailureWidget;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Loading Screen"))
class THEAWAKEN_API UAwakenLoadingSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UAwakenLoadingSettings();

    static const UAwakenLoadingSettings* get();

    /** QUERY. Designer overrides first, then the built-in B16 table. Null means the reason is unknown. */
    const FS_LoadingReasonRule* findRule(FGameplayTag reasonTag) const;

    /** QUERY. The ground-ready radius never exceeds the fixed streaming range (B16 3.3, PROPOSED). */
    float getEffectiveGroundRadius() const;

    /** DT_LoadingScreen, rows of FS_LoadingScreenRow. Empty means the plain black cover with the game name. */
    UPROPERTY(Config, EditAnywhere, Category = "Assets", meta = (RequiredAssetDataTags = "RowStructure=/Script/TheAwaken.S_LoadingScreenRow"))
    TSoftObjectPtr<UDataTable> screenTable;

    /** W_LoadingScreen, a Blueprint child of ULoadingCoverWidget. */
    UPROPERTY(Config, EditAnywhere, Category = "Assets")
    TSoftClassPtr<ULoadingCoverWidget> coverWidgetClass;

    /** W_LoadingScreenBridge, a Blueprint child of ULoadingBridgeWidget. Shown by the engine while the map switches. */
    UPROPERTY(Config, EditAnywhere, Category = "Assets")
    TSoftClassPtr<ULoadingBridgeWidget> bridgeWidgetClass;

    /** W_LoadingFailure, a Blueprint child of ULoadingFailureWidget. The failure dialogue of B16 3.6. */
    UPROPERTY(Config, EditAnywhere, Category = "Assets")
    TSoftClassPtr<ULoadingFailureWidget> failureWidgetClass;

    /** Overrides of the built-in rules. A rule here replaces the default for the same reason tag. */
    UPROPERTY(Config, EditAnywhere, Category = "Rules")
    TArray<FS_LoadingReasonRule> reasonRules;

    UPROPERTY(Config, EditAnywhere, Category = "Timing", meta = (ClampMin = "0", Units = "s"))
    float fadeSeconds = 0.4f;

    /** How often the short-lived check runs while a cover is up (timeouts, ground, sleep skip, minimum time). */
    UPROPERTY(Config, EditAnywhere, Category = "Timing", meta = (ClampMin = "0.05", Units = "s"))
    float tickIntervalSeconds = 0.25f;

    UPROPERTY(Config, EditAnywhere, Category = "Ground", meta = (ClampMin = "0", Units = "cm"))
    float groundReadyRadiusCm = 5000.0f;

    /** PLACEHOLDER. The fixed streaming range of decision D1 lives in data elsewhere once that exists; point this at it then. */
    UPROPERTY(Config, EditAnywhere, Category = "Ground", meta = (ClampMin = "0", Units = "cm"))
    float streamingRangeCm = 20000.0f;

    UPROPERTY(Config, EditAnywhere, Category = "Ground", meta = (ClampMin = "0", Units = "cm"))
    float groundTraceUpCm = 200.0f;

    UPROPERTY(Config, EditAnywhere, Category = "Ground", meta = (ClampMin = "0", Units = "cm"))
    float groundTraceDownCm = 2000.0f;

    /** The ground must pass this many checks in a row, so one lucky frame does not lift the cover. */
    UPROPERTY(Config, EditAnywhere, Category = "Ground", meta = (ClampMin = "1"))
    int32 groundStableChecks = 2;

    /** D10 (FIX-6): the ShadersReady gate opens when PSO precaching and the asset preload are done, or after this many seconds from the cover
     *  going up, whichever comes first. It never fails the load. The value is set by testing (10 s is the analysis's example). Keep it well
     *  below the reasons' timeouts so the gate always opens on its own. */
    UPROPERTY(Config, EditAnywhere, Category = "Shaders", meta = (ClampMin = "0", Units = "s"))
    float shadersReadyTimeoutSeconds = 10.0f;

    /** Z order used only while no Common UI layer host exists (the interim path of step 7). */
    UPROPERTY(Config, EditAnywhere, Category = "Interim")
    int32 interimViewportZOrder = 10000;

    /** Text keys (Doc R10). PROPOSED names; add them to ST_UI in step 10. */
    UPROPERTY(Config, EditAnywhere, Category = "Text")
    FName gameNameKey = TEXT("UI.Loading.GameName");

    UPROPERTY(Config, EditAnywhere, Category = "Text")
    FName previousSaveNoticeKey = TEXT("UI.Loading.PreviousSaveLoaded");

    UPROPERTY(Config, EditAnywhere, Category = "Text")
    FName tryAgainKey = TEXT("UI.Loading.TryAgain");

    UPROPERTY(Config, EditAnywhere, Category = "Text")
    FName returnToMenuKey = TEXT("UI.Loading.ReturnToMenu");

private:
    static const TArray<FS_LoadingReasonRule>& defaultRules();
};
