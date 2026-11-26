#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "UIHUDSettingsFramework/00Enums/E_UIHUDSettingsFramework.h"
#include "UIHUDSettingsFramework/01Structs/S_UIHUDSettingsFramework.h"
#include "AwakenGameUserSettings.generated.h"

class UDA_SettingsConfig;

/**
 * Project-specific settings class. Holds every row that is NOT one of the engine's own
 * bucketed quality settings: each is a thin get/set pair that reads or writes a console
 * variable and persists through UPROPERTY(Config). Plus the Display rows that need C++
 * (Monitor Select), the single-number values (volumes, grade, comfort, gamepad) and the
 * pending-change logic of the risky rows.
 */
UCLASS(BlueprintType)
class THEAWAKEN_API UAwakenGameUserSettings : public UGameUserSettings{
    GENERATED_BODY()

public:
    UAwakenGameUserSettings();

    static UAwakenGameUserSettings* get();

    // ================= Graphics: console-variable rows, presets, benchmark =================

    // The one entry point the options menu uses to read a row by option. Bool and enum rows are
    // folded to int32 so the menu's int-based rows treat every row the same way.
    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getOptionsValue(E_SettingsOption optionType) const;

    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void applyOptionValue(E_SettingsOption optionType, int32 value);

    // Re-applies every stored value to its console variable. Call once after settings load
    // (the game instance Init, Step 13.5).
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    virtual void applyNonNativeSettings();

    // Applies one full preset: the DT_GraphicsPresets row of this tier and of the current
    // isDlssSupported() result, plus Overall itself. The single source of truth for "make every
    // option match tier N": first launch, the Overall row and Reset all call this and never touch
    // options directly. Saves once at the end.
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void applyPreset(int32 tier);

    // The preset of the benchmark tier, or of the fallback tier (Medium) when no tier is stored.
    // This is the whole of the Graphics panel's Reset button (Step 13.16).
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void applyRecommendedGraphics();

    // True when a fresh benchmark should run: no tier stored yet, and fewer than 2 attempts made.
    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    bool shouldRunInitialBenchmark() const;

    // True once a benchmark has produced a usable tier.
    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    bool hasRunInitialBenchmark() const{ return benchmarkTier >= 0; }

    // The stored tier, or -1 if none has been recorded yet.
    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getBenchmarkTier() const{ return benchmarkTier; }

    // Dev only (the Awaken.Settings.ResetBenchmark command, Step 14.2): tier back to -1, attempts to 0.
    void resetBenchmarkState();

    // AWAKEN: read-only getters for the dev command Awaken.Settings.Dump (the members are protected).
    int32 getBenchmarkAttempts() const{ return benchmarkAttempts; }
    E_RiskyChange getPendingRiskyKind() const{ return pendingRisky.kind; }

    // Runs the hardware benchmark once. On a valid CPU and GPU result it derives a tier (0..3),
    // stores it and resets benchmarkAttempts to 0. On an invalid result benchmarkTier is left
    // untouched (-1). It does NOT call ApplyHardwareBenchmarkResults(): applyPreset is the only
    // thing allowed to set option values from a benchmark.
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void runBenchmark(int32 workScale = 10, float cpuMultiplier = 1.0f, float gpuMultiplier = 1.0f);

    // Call once, early (the loading cover, first launch, gated by shouldRunInitialBenchmark()).
    // Increments and saves benchmarkAttempts, runs runBenchmark(), then applyPreset(): Medium (1)
    // if the benchmark failed.
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void runFirstLaunchSetup(int32 workScale = 10, float cpuMultiplier = 1.0f, float gpuMultiplier = 1.0f);

    // ---------------- LOD Bias ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setLodBias(int32 inValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getLodBias() const{ return lodBias; }

    // ---------------- Anisotropic Filtering ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setAnisotropicFiltering(int32 inValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getAnisotropicFiltering() const{ return anisotropicFiltering; }

    // ---------------- Bloom ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setBloomQuality(int32 inValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getBloomQuality() const{ return bloomQuality; }

    // ---------------- Volumetric Fog ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setVolumetricFogQuality(int32 inValue);  // 0 = off, 1+ = quality tier

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getVolumetricFogQuality() const{ return volumetricFogQuality; }

    // ---------------- Ambient Occlusion (Lumen ExtraAO) ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setAmbientOcclusion(int32 inValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getAmbientOcclusion() const{ return ambientOcclusion; }

    // ---------------- Motion Blur ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setMotionBlurQuality(int32 inValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getMotionBlurQuality() const{ return motionBlurQuality; }

    // ---------------- Foliage Fade-Out ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setFoliageFadeOut(int32 inValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    int32 getFoliageFadeOut() const{ return foliageFadeOut; }

    // ---------------- Ray Tracing ----------------
    UFUNCTION(BlueprintCallable, Category = "Graphics Options")
    void setRayTracingEnabled(bool enabled);

    UFUNCTION(BlueprintPure, Category = "Graphics Options")
    bool getRayTracingEnabled() const{ return rayTracingEnabled; }

    // ---------------- Upscaling family ----------------
    // Enables the chosen method's console variables or plugin and explicitly disables the other two.
    UFUNCTION(BlueprintCallable, Category = "Graphics Options|Upscaling")
    void setUpscalingMethod(E_UpscalingMethod newMethod);

    UFUNCTION(BlueprintPure, Category = "Graphics Options|Upscaling")
    E_UpscalingMethod getUpscalingMethod() const{ return upscalingMethod; }

    // Branches on the active method and writes to its quality console variable. newValue is a
    // CANONICAL index, 0..4, meaning 0 Ultra Performance, 1 Performance, 2 Balanced, 3 Quality,
    // 4 Native, whichever backend is active. Each branch remaps it to that backend's own ordering
    // (TSR, FSR and DLSS all order their quality tiers differently).
    UFUNCTION(BlueprintCallable, Category = "Graphics Options|Upscaling")
    void setUpscalingQuality(int32 newValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options|Upscaling")
    int32 getUpscalingQuality() const{ return upscalingQuality; }

    // DLSS only. The panel only calls this while Upscaling == DLSS.
    UFUNCTION(BlueprintCallable, Category = "Graphics Options|Upscaling")
    void setFrameGeneration(bool enabled);

    UFUNCTION(BlueprintPure, Category = "Graphics Options|Upscaling")
    bool getFrameGeneration() const{ return frameGenerationEnabled; }

    // DLSS only. The panel only calls this while Upscaling == DLSS.
    UFUNCTION(BlueprintCallable, Category = "Graphics Options|Upscaling")
    void setSharpening(int32 newValue);

    UFUNCTION(BlueprintPure, Category = "Graphics Options|Upscaling")
    int32 getSharpening() const{ return sharpeningValue; }

    UFUNCTION(BlueprintPure, Category = "Graphics Options|Upscaling")
    bool isDlssSupported() const;

    // DLSS Frame Generation needs an RTX 40 series or newer on top of plain DLSS support
    // (isDlssSupported() alone is also true for RTX 20 and 30 series, where it is NOT available).
    UFUNCTION(BlueprintPure, Category = "Graphics Options|Upscaling")
    bool isFrameGenerationSupported() const;

    // Forwards to UGameUserSettings::IsGlobalIlluminationAllowed (UE 5.8). The real engine
    // signature takes a world context object (confirmed with a compiler error against the 5.8
    // header): pass any object with a world, for example the options widget.
    UFUNCTION(BlueprintPure, Category = "Graphics Options", meta = (WorldContext = "worldContextObject"))
    bool isGIAllowed(UObject* worldContextObject) const;

    // ================= Display: monitor select and the risky rows =================

    // Friendly names of all connected monitors, in FDisplayMetrics order. The index into this
    // array is the index setActiveMonitor expects.
    UFUNCTION(BlueprintCallable, Category = "Display Options|Monitor")
    TArray<FString> getMonitorNames() const;

    // Selects which monitor the window or fullscreen output targets. Re-read the resolution list
    // afterwards (it is per monitor). UNVERIFIED, see the .cpp.
    UFUNCTION(BlueprintCallable, Category = "Display Options|Monitor")
    void setActiveMonitor(int32 monitorIndex);

    // Index of the active monitor (UGameUserSettings::GetDisplayIndex()), -1 if none set yet.
    UFUNCTION(BlueprintPure, Category = "Display Options|Monitor")
    int32 getActiveMonitorIndex() const;

    // The supported resolutions of the active monitor (wraps GetSupportedFullscreenResolutions).
    UFUNCTION(BlueprintPure, Category = "Display Options")
    TArray<FIntPoint> getSupportedResolutionList() const;

    // Risky rows (Step 13.6): store the previous value, apply the new one. The panel then sends
    // the confirm request (Step 13.7) and calls keep or discard from the answer.
    UFUNCTION(BlueprintCallable, Category = "Display Options")
    void beginRiskyChange(E_RiskyChange kind, int32 newValue);

    UFUNCTION(BlueprintCallable, Category = "Display Options")
    void keepRiskyChange();

    UFUNCTION(BlueprintCallable, Category = "Display Options")
    void discardRiskyChange();

    UFUNCTION(BlueprintPure, Category = "Display Options")
    bool hasPendingRiskyChange() const{ return pendingRisky.kind != E_RiskyChange::None; }

    // ================= Awaken additions: single-number values =================
    // Volumes, display grade, comfort and gamepad values (D-27). The range and the default of
    // each are in DA_SettingsConfig.valueRanges.

    UFUNCTION(BlueprintPure, Category = "Settings")
    float getValue(E_SettingsValue value) const;

    // Stores the value (clamped to the data range). commit == false: raises Settings.Changed
    // only (a slider being dragged). commit == true: also saves, which raises Settings.Changed
    // through SaveSettings (a slider released, a toggle).
    UFUNCTION(BlueprintCallable, Category = "Settings")
    void setValue(E_SettingsValue value, float newValue, bool commit);

    UFUNCTION(BlueprintCallable, Category = "Settings")
    void resetValue(E_SettingsValue value);

    UFUNCTION(BlueprintPure, Category = "Settings")
    FString getOutputDeviceId() const{ return outputDeviceId; }

    UFUNCTION(BlueprintCallable, Category = "Settings")
    void setOutputDeviceId(const FString& deviceId);

    UFUNCTION(BlueprintPure, Category = "Settings")
    FString getCultureName() const{ return cultureName; }

    UFUNCTION(BlueprintCallable, Category = "Settings")
    void setCultureName(const FString& culture);

    // Every save raises Settings.Changed once (no payload, D-3), so the panels,
    // which already call SaveSettings after each change, need no extra node (D-35).
    virtual void SaveSettings() override;

    const UDA_SettingsConfig* getConfig() const;

    // Raises Settings.Changed on the local game instance.
    void broadcastChanged() const;

protected:
    // ---- Graphics config members ----
    UPROPERTY(Config)
    int32 lodBias = 2;

    UPROPERTY(Config)
    int32 anisotropicFiltering = 2;

    UPROPERTY(Config)
    int32 bloomQuality = 2;

    UPROPERTY(Config)
    int32 volumetricFogQuality = 2;

    UPROPERTY(Config)
    int32 ambientOcclusion = 2;

    UPROPERTY(Config)
    int32 motionBlurQuality = 2;

    UPROPERTY(Config)
    int32 foliageFadeOut = 2;

    UPROPERTY(Config)
    bool rayTracingEnabled = false;

    UPROPERTY(Config)
    E_UpscalingMethod upscalingMethod = E_UpscalingMethod::Tsr;

    // Canonical: 0 Ultra Performance .. 4 Native, 2 Balanced default.
    UPROPERTY(Config)
    int32 upscalingQuality = 2;

    UPROPERTY(Config)
    bool frameGenerationEnabled = false;

    UPROPERTY(Config)
    int32 sharpeningValue = 0;

    // -1 = not yet run.
    UPROPERTY(Config)
    int32 benchmarkTier = -1;

    UPROPERTY(Config)
    int32 benchmarkAttempts = 0;

    // ---- Awaken additions ----
    UPROPERTY(Config)
    TArray<float> numberValues;

    UPROPERTY(Config)
    FString outputDeviceId;

    UPROPERTY(Config)
    FString cultureName;

    UPROPERTY()
    FS_PendingRiskyChange pendingRisky;

private:
    void ensureStorage();
    const FS_GraphicsPresetRow* findPreset(int32 tier, bool dlssVariant) const;
    static void setCvarInt(const TCHAR* cvarName, int32 value);
    static void setCvarFloat(const TCHAR* cvarName, float value);
};
