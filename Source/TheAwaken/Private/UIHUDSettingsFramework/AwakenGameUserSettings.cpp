#include "UIHUDSettingsFramework/AwakenGameUserSettings.h"
#include "UIHUDSettingsFramework/DA_SettingsConfig.h"
#include "UIHUDSettingsFramework/AwakenUISettings.h"
#include "UIHUDSettingsFramework/AwakenUILog.h"
// The guide's file used T_Settings_Changed and FS_SettingsChangedMessage without these two includes.
#include "UIHUDSettingsFramework/02Tags/T_UIHUDSettingsFramework.h"
#include "UIHUDSettingsFramework/01Structs/S_UIHUDSettingsFramework.h"
#include "HAL/IConsoleManager.h"
#include "Engine/Engine.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameFramework/GameplayMessageSubsystem.h"
// The NVIDIA headers exist only when the DLSS plugins are enabled and their modules (DLSSBlueprint,
// StreamlineDLSSGBlueprint) are in TheAwaken.Build.cs. Without them the file still compiles and DLSS
// and Frame Generation report "not supported", so the rows disappear (the same "disappear, not grey out" rule).
#if __has_include("DLSSLibrary.h")
#include "DLSSLibrary.h"
#define AWAKEN_HAS_DLSS_LIBRARY 1
#else
#define AWAKEN_HAS_DLSS_LIBRARY 0
#endif
// NVIDIA's own guide names the class UStreamlineLibraryDLSSG::IsDLSSGSupported(). This header
// name was a guess that compiled, so it is right: keep it.
#if __has_include("StreamlineLibraryDLSSG.h")
#include "StreamlineLibraryDLSSG.h"
#define AWAKEN_HAS_STREAMLINE_DLSSG 1
#else
#define AWAKEN_HAS_STREAMLINE_DLSSG 0
#endif
// Monitor Select. FDisplayMetrics and FMonitorInfo live in the ApplicationCore module
// (Build.cs, Step 1.2).
#include "GenericPlatform/GenericApplication.h"

UAwakenGameUserSettings::UAwakenGameUserSettings(){
}

UAwakenGameUserSettings* UAwakenGameUserSettings::get(){
    return (GEngine != nullptr) ? Cast<UAwakenGameUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

const UDA_SettingsConfig* UAwakenGameUserSettings::getConfig() const{
    return GetDefault<UAwakenUISettings>()->settingsConfig.LoadSynchronous();
}

// ---------------------------------------------------------------------
// Small helpers: every row below is "map the dropdown index to a value and write it to a
// console variable". These two functions are the only place that touches IConsoleManager.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::setCvarInt(const TCHAR* cvarName, int32 value){
    if(IConsoleVariable* cvar = IConsoleManager::Get().FindConsoleVariable(cvarName)){
        cvar->Set(value, ECVF_SetByGameSetting);
    }else{
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: console variable '%s' not found"), *getUIRoleName(nullptr), cvarName);
    }
}

void UAwakenGameUserSettings::setCvarFloat(const TCHAR* cvarName, float value){
    if(IConsoleVariable* cvar = IConsoleManager::Get().FindConsoleVariable(cvarName)){
        cvar->Set(value, ECVF_SetByGameSetting);
    }else{
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: console variable '%s' not found"), *getUIRoleName(nullptr), cvarName);
    }
}

// ---------------------------------------------------------------------
// LOD Bias: two console variables driven by one dropdown.
// TODO: tune the stepped values below in the editor before shipping.
// They are placeholders, not confirmed numbers.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::setLodBias(int32 inValue){
    lodBias = inValue;
    static const float staticMeshScale[] = { 2.0f, 1.5f, 1.0f, 0.5f }; // Low..Ultra, higher = cheaper
    static const int32 skeletalBias[] = { 2, 1, 0, -1 };
    const int32 index = FMath::Clamp(inValue, 0, 3);
    setCvarFloat(TEXT("r.StaticMeshLODDistanceScale"), staticMeshScale[index]);
    setCvarInt(TEXT("r.SkeletalMeshLODBias"), skeletalBias[index]);
}

// Anisotropic Filtering. TODO: confirm the stepped values.
void UAwakenGameUserSettings::setAnisotropicFiltering(int32 inValue){
    anisotropicFiltering = inValue;
    static const int32 steps[] = { 0, 2, 4, 8, 16 }; // Off/Low/Medium/High/Ultra
    const int32 index = FMath::Clamp(inValue, 0, 4);
    setCvarInt(TEXT("r.MaxAnisotropy"), steps[index]);
}

// Bloom
void UAwakenGameUserSettings::setBloomQuality(int32 inValue){
    bloomQuality = inValue;
    setCvarInt(TEXT("r.BloomQuality"), FMath::Clamp(inValue, 0, 5));
}

// Volumetric Fog: an on/off variable plus a quality variable.
// The GridSizeZ steps are a starting point; verify cost and quality on the target GPU before locking.
void UAwakenGameUserSettings::setVolumetricFogQuality(int32 inValue){
    volumetricFogQuality = inValue;
    if(inValue <= 0){
        setCvarInt(TEXT("r.VolumetricFog"), 0);
        return;
    }
    setCvarInt(TEXT("r.VolumetricFog"), 1);
    static const int32 gridSizeZSteps[] = { 32, 64, 128 }; // Low/Medium/High, index 1..3
    const int32 index = FMath::Clamp(inValue - 1, 0, 2);
    setCvarInt(TEXT("r.VolumetricFog.GridSizeZ"), gridSizeZSteps[index]);
}

// Ambient Occlusion -> Lumen ExtraAmbientOcclusion.
// TODO: confirm the High-tier top value in the editor. 1.5 was the
// spec's suggestion, not an Epic-documented hard number.
void UAwakenGameUserSettings::setAmbientOcclusion(int32 inValue){
    ambientOcclusion = inValue;
    static const float steps[] = { 0.0f, 0.5f, 1.0f, 1.5f }; // Off/Low/Medium/High
    const int32 index = FMath::Clamp(inValue, 0, 3);
    setCvarFloat(TEXT("r.Lumen.ScreenProbeGather.ExtraAmbientOcclusion"), steps[index]);
}

// Motion Blur
void UAwakenGameUserSettings::setMotionBlurQuality(int32 inValue){
    motionBlurQuality = inValue; // 0 = off
    setCvarInt(TEXT("r.MotionBlurQuality"), FMath::Clamp(inValue, 0, 4));
}

// Foliage Fade-Out -> foliage.LODDistanceScale.
// This is a MULTIPLIER on each instance's authored fade distance, not an absolute distance.
void UAwakenGameUserSettings::setFoliageFadeOut(int32 inValue){
    foliageFadeOut = inValue;
    static const float steps[] = { 0.5f, 0.75f, 1.0f, 1.5f }; // Low/Medium/High/Ultra
    const int32 index = FMath::Clamp(inValue, 0, 3);
    setCvarFloat(TEXT("foliage.LODDistanceScale"), steps[index]);
}

// Ray Tracing: simple on/off. Gating Reflections and Shadow Quality on it is deferred.
void UAwakenGameUserSettings::setRayTracingEnabled(bool enabled){
    rayTracingEnabled = enabled;
    setCvarInt(TEXT("r.RayTracing.Enable"), enabled ? 1 : 0);
}

// ---------------------------------------------------------------------
// The upscaling family. Ported exactly; do not "improve" it.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::setUpscalingMethod(E_UpscalingMethod newMethod){
    upscalingMethod = newMethod;

    // Start from "everything off", then enable exactly one.
    setCvarInt(TEXT("r.FidelityFX.FSR.Enabled"), 0);
    setCvarInt(TEXT("r.NGX.DLSS.Enable"), 0);
    // NIS defaults to 1 from plugin load; it must be explicitly disabled as a spatial upscaler.
    // This is separate from r.NIS.Enable (the sharpening pass).
    setCvarInt(TEXT("r.NIS.Upscaling"), 0);

    switch(newMethod){
        case E_UpscalingMethod::Tsr:
            setCvarInt(TEXT("r.AntiAliasingMethod"), 4); // 4 = TSR
            break;

        case E_UpscalingMethod::Fsr:
            setCvarInt(TEXT("r.FidelityFX.FSR.Enabled"), 1);
            break;

        case E_UpscalingMethod::Dlss:
            setCvarInt(TEXT("r.NGX.DLSS.Enable"), 1);
            break;

        case E_UpscalingMethod::None:
        default:
            // Nothing to enable; leave the AA method at whatever the project default is.
            break;
    }

    // Re-apply the quality for whichever method is now active so the numbers stay in sync
    // with the dropdown.
    setUpscalingQuality(upscalingQuality);

    if(newMethod != E_UpscalingMethod::Dlss){
        // Frame Generation and Sharpening are DLSS children. If we just switched away from
        // DLSS, make sure they are off at the console variable level even though the panel
        // should already be hiding their rows.
        if(frameGenerationEnabled){
            setFrameGeneration(false);
        }
        // NIS must turn off when leaving DLSS, or it keeps sharpening an image (TSR or FSR)
        // that nobody asked it to touch.
        setCvarInt(TEXT("r.NIS.Enable"), 0);
    }else{
        // Coming back to DLSS with a non-zero Sharpening value: turn NIS back on.
        // setSharpening no longer does this unprompted.
        setSharpening(sharpeningValue);
    }
}

// ---------------------------------------------------------------------
// Upscaling Quality: one generic row shared by TSR, FSR and DLSS.
//
// The three backends order their own quality tiers differently:
//   - TSR only has 3 usable tiers (r.ScreenPercentage: 50 / 67 / 100).
//   - FSR's QualityMode runs BEST first: 0 = Native AA .. 4 = Ultra Performance.
//   - DLSS's Quality enum runs CHEAPEST first: 0 = Performance .. 4 = DLAA.
//
// newValue is therefore a CANONICAL index (0 = Ultra Performance .. 4 = Native), independent of
// the backend, and each branch remaps it into the backend's own ordering. Without the maps, one
// raw index would mean three different things.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::setUpscalingQuality(int32 newValue){
    upscalingQuality = newValue;
    const int32 canonical = FMath::Clamp(newValue, 0, 4); // 0 = Ultra Perf .. 4 = Native

    switch(upscalingMethod){
        case E_UpscalingMethod::Tsr:{
            // TSR only exposes 3 real tiers. Fold the 5 canonical steps down:
            // {UltraPerf, Perf} -> 50, {Balanced, Quality} -> 67, Native -> 100.
            static const float screenPct[] = { 50.f, 50.f, 67.f, 67.f, 100.f };
            setCvarFloat(TEXT("r.ScreenPercentage"), screenPct[canonical]);
            break;
        }
        case E_UpscalingMethod::Fsr:{
            // FSR QualityMode: 0 = Native AA, 1 = Quality, 2 = Balanced, 3 = Performance,
            // 4 = Ultra Performance: the reverse of the canonical order.
            static const int32 fsrMap[] = { 4, 3, 2, 1, 0 };
            setCvarInt(TEXT("r.FidelityFX.FSR.QualityMode"), fsrMap[canonical]);
            break;
        }
        case E_UpscalingMethod::Dlss:{
            // DLSS Quality: 0 = Performance, 1 = Balanced, 2 = Quality, 3 = Ultra Performance,
            // 4 = DLAA. Canonical {UltraPerf, Perf, Balanced, Quality, Native} -> DLSS {3,0,1,2,4}.
            static const int32 dlssMap[] = { 3, 0, 1, 2, 4 };
            setCvarInt(TEXT("r.NGX.DLSS.Quality"), dlssMap[canonical]);
            break;
        }
        case E_UpscalingMethod::None:
        default:
            break;
    }
}

// ---------------------------------------------------------------------
// Frame Generation. Guarded on isFrameGenerationSupported() so a caller that skips the row
// visibility check (for example applyPreset applying a preset built for an RTX 40 series PC
// onto an RTX 30 series one) cannot silently turn on something the hardware cannot do.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::setFrameGeneration(bool enabled){
    enabled = enabled && isFrameGenerationSupported();
    frameGenerationEnabled = enabled;
    setCvarInt(TEXT("r.Streamline.DLSSG.Enable"), enabled ? 1 : 0);

    if(enabled){
        // REQUIRED: VSync + Frame Generation causes stutter. Both lines are needed: the console
        // variable AND the engine's own setting (a later ApplySettings would turn VSync back on
        // from the engine's stored value otherwise).
        setCvarInt(TEXT("r.VSync"), 0);
        SetVSyncEnabled(false);
    }
}

// ---------------------------------------------------------------------
// Sharpening. NIS is only on when the value is above 0 AND DLSS is the active method;
// setUpscalingMethod handles turning it off or on when the method itself changes.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::setSharpening(int32 newValue){
    sharpeningValue = newValue;
    // NVIDIA removed native DLSS sharpening (r.NGX.DLSS.Sharpness / r.NGX.DLSS.PreferNISSharpen,
    // plus the matching Blueprint functions) in DLSS UE plugin 8.3.0. The RTX UI Developer
    // Guidelines now say NIS is the preferred sharpening path for DLSS. This only sets NIS's
    // sharpening pass (r.NIS.Enable), NOT r.NIS.Upscaling: that variable controls NIS as a
    // spatial upscaler and must stay off while DLSS is the active upscaler, or the two plugins
    // fight over FViewFamily::SetPrimarySpatialUpscalerInterface.
    // Requires the NIS plugin to be enabled in the project.
    static const float steps[] = { 0.0f, 0.3f, 0.6f, 1.0f };
    const int32 index = FMath::Clamp(newValue, 0, 3);
    const bool nisOn = (index > 0) && (upscalingMethod == E_UpscalingMethod::Dlss);
    setCvarInt(TEXT("r.NIS.Enable"), nisOn ? 1 : 0);
    setCvarFloat(TEXT("r.NIS.Sharpness"), steps[index]);
}

// ---------------------------------------------------------------------
// Capability checks. These decide whether a row or an option even appears, not whether it is
// greyed out.
// ---------------------------------------------------------------------
bool UAwakenGameUserSettings::isDlssSupported() const{
    // The DLSS/Streamline plugin is enabled: defer to its own hardware and driver check. It
    // returns false on non-RTX hardware or old drivers, which is exactly the "disappear, not grey
    // out" behaviour wanted for the Upscaling row.
#if AWAKEN_HAS_DLSS_LIBRARY
    return UDLSSLibrary::IsDLSSSupported();
#else
    return false;
#endif
}

// isDlssSupported() alone is true for RTX 20 and 30 series, which cannot run Frame Generation.
// That needs an RTX 40 series or newer, which is what the Streamline DLSS-G check answers.
bool UAwakenGameUserSettings::isFrameGenerationSupported() const{
#if AWAKEN_HAS_STREAMLINE_DLSSG
    return isDlssSupported() && UStreamlineLibraryDLSSG::IsDLSSGSupported();
#else
    return false;
#endif
}

bool UAwakenGameUserSettings::isGIAllowed(UObject* worldContextObject) const{
    // Confirmed through a compiler error against the real 5.8 engine header:
    // UGameUserSettings::IsGlobalIlluminationAllowed(UObject* WorldContextObject) const.
    // The first assumption of a zero-argument signature was wrong.
    return Super::IsGlobalIlluminationAllowed(worldContextObject);
}

// ---------------------------------------------------------------------
// Reading and writing a row by option (the switch the whole panel uses).
// ---------------------------------------------------------------------
int32 UAwakenGameUserSettings::getOptionsValue(E_SettingsOption optionType) const{
    switch(optionType){
        case E_SettingsOption::Overall:              return GetOverallScalabilityLevel();
        case E_SettingsOption::GlobalIllumination:   return GetGlobalIlluminationQuality();
        case E_SettingsOption::Shadow:               return GetShadowQuality();
        case E_SettingsOption::AntiAliasing:         return GetAntiAliasingQuality();
        case E_SettingsOption::ViewDistance:         return GetViewDistanceQuality();
        case E_SettingsOption::TextureQuality:       return GetTextureQuality();
        case E_SettingsOption::Effects:              return GetVisualEffectQuality();
        case E_SettingsOption::Reflections:          return GetReflectionQuality();
        case E_SettingsOption::PostProcessing:       return GetPostProcessingQuality();
        case E_SettingsOption::LodBias:              return getLodBias();
        case E_SettingsOption::AnisotropicFiltering: return getAnisotropicFiltering();
        case E_SettingsOption::VolumetricFog:        return getVolumetricFogQuality();
        case E_SettingsOption::AmbientOcclusion:     return getAmbientOcclusion();
        case E_SettingsOption::Bloom:                return getBloomQuality();
        case E_SettingsOption::Upscaling:            return static_cast<int32>(getUpscalingMethod());
        case E_SettingsOption::UpscalingQuality:     return getUpscalingQuality();
        case E_SettingsOption::FrameGeneration:      return getFrameGeneration() ? 1 : 0;
        case E_SettingsOption::Sharpening:           return getSharpening();
        case E_SettingsOption::RayTracing:           return getRayTracingEnabled() ? 1 : 0;
        case E_SettingsOption::MotionBlur:           return getMotionBlurQuality();
        case E_SettingsOption::FoliageFadeOut:       return getFoliageFadeOut();
        default:
            UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: getOptionsValue: unhandled option %d"), *getUIRoleName(nullptr), static_cast<int32>(optionType));
            return 0;
    }
}

void UAwakenGameUserSettings::applyOptionValue(E_SettingsOption optionType, int32 value){
    switch(optionType){
        case E_SettingsOption::Overall:              SetOverallScalabilityLevel(value); break;
        case E_SettingsOption::GlobalIllumination:   SetGlobalIlluminationQuality(value); break;
        case E_SettingsOption::Shadow:               SetShadowQuality(value); break;
        case E_SettingsOption::AntiAliasing:         SetAntiAliasingQuality(value); break;
        case E_SettingsOption::ViewDistance:         SetViewDistanceQuality(value); break;
        case E_SettingsOption::TextureQuality:       SetTextureQuality(value); break;
        case E_SettingsOption::Effects:              SetVisualEffectQuality(value); break;
        case E_SettingsOption::Reflections:          SetReflectionQuality(value); break;
        case E_SettingsOption::PostProcessing:       SetPostProcessingQuality(value); break;
        case E_SettingsOption::LodBias:              setLodBias(value); break;
        case E_SettingsOption::AnisotropicFiltering: setAnisotropicFiltering(value); break;
        case E_SettingsOption::VolumetricFog:        setVolumetricFogQuality(value); break;
        case E_SettingsOption::AmbientOcclusion:     setAmbientOcclusion(value); break;
        case E_SettingsOption::Bloom:                setBloomQuality(value); break;
        case E_SettingsOption::Upscaling:            setUpscalingMethod(static_cast<E_UpscalingMethod>(value)); break;
        case E_SettingsOption::UpscalingQuality:     setUpscalingQuality(value); break;
        case E_SettingsOption::FrameGeneration:      setFrameGeneration(value > 0); break;
        case E_SettingsOption::Sharpening:           setSharpening(value); break;
        case E_SettingsOption::RayTracing:           setRayTracingEnabled(value > 0); break;
        case E_SettingsOption::MotionBlur:           setMotionBlurQuality(value); break;
        case E_SettingsOption::FoliageFadeOut:       setFoliageFadeOut(value); break;
        default:
            UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: applyOptionValue: unhandled option %d"), *getUIRoleName(nullptr), static_cast<int32>(optionType));
            break;
    }
}

// ---------------------------------------------------------------------
// Startup, presets and the benchmark.
// ---------------------------------------------------------------------

// Call once after the settings are loaded (the game instance Init) so every console
// variable matches the saved config values, not just the engine defaults.
void UAwakenGameUserSettings::applyNonNativeSettings(){
    ensureStorage();
    // AWAKEN: a config copied from a PC with DLSS must not enable DLSS on a PC without it.
    if(upscalingMethod == E_UpscalingMethod::Dlss && !isDlssSupported()){
        upscalingMethod = E_UpscalingMethod::Fsr;
    }
    setLodBias(lodBias);
    setAnisotropicFiltering(anisotropicFiltering);
    setBloomQuality(bloomQuality);
    setVolumetricFogQuality(volumetricFogQuality);
    setAmbientOcclusion(ambientOcclusion);
    setMotionBlurQuality(motionBlurQuality);
    setFoliageFadeOut(foliageFadeOut);
    setRayTracingEnabled(rayTracingEnabled);
    setUpscalingMethod(upscalingMethod); // also re-applies upscalingQuality
    if(upscalingMethod == E_UpscalingMethod::Dlss){
        setFrameGeneration(frameGenerationEnabled);
        setSharpening(sharpeningValue);
    }
}

// ---------------------------------------------------------------------
// applyPreset. Finds the DT_GraphicsPresets row for this tier and the current isDlssSupported()
// result, then applies every column. Upscaling is applied before its three dependents (Super
// Resolution, Frame Generation, Sharpening) because they read upscalingMethod internally.
// Frame Generation is additionally clamped to what the PC can do: a High or Ultra DLSS preset
// authored for an RTX 40 series PC must not turn Frame Generation on for an RTX 20 or 30 series.
// ---------------------------------------------------------------------
const FS_GraphicsPresetRow* UAwakenGameUserSettings::findPreset(int32 tier, bool dlssVariant) const{
    const UDA_SettingsConfig* config = getConfig();
    UDataTable* presetsTable = (config != nullptr) ? config->graphicsPresets.LoadSynchronous() : nullptr;
    if(presetsTable == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: DT_GraphicsPresets is not set in DA_SettingsConfig"), *getUIRoleName(nullptr));
        return nullptr;
    }
    const FS_GraphicsPresetRow* foundRow = nullptr;
    presetsTable->ForeachRow<FS_GraphicsPresetRow>(TEXT("findPreset"),
        [&foundRow, tier, dlssVariant](const FName& /*key*/, const FS_GraphicsPresetRow& row){
            if(foundRow == nullptr && row.tier == tier && row.dlssVariant == dlssVariant){
                foundRow = &row;
            }
        });
    return foundRow;
}

void UAwakenGameUserSettings::applyPreset(int32 tier){
    tier = FMath::Clamp(tier, 0, 3);
    const bool dlss = isDlssSupported();
    const FS_GraphicsPresetRow* foundRow = findPreset(tier, dlss);
    if(foundRow == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: applyPreset: no DT_GraphicsPresets row for tier %d, DLSS %d"), *getUIRoleName(nullptr), tier, dlss ? 1 : 0);
        return;
    }

    // Overall first, as the old logic did.
    applyOptionValue(E_SettingsOption::Overall, tier);

    // Global Illumination is applied like every other option even though its row may be hidden
    // in the panel. Hardware that does not allow GI is assumed to ignore the value harmlessly
    // (unverified; see Appendix F.1).
    applyOptionValue(E_SettingsOption::GlobalIllumination, foundRow->globalIllumination);
    applyOptionValue(E_SettingsOption::Shadow, foundRow->shadow);
    applyOptionValue(E_SettingsOption::AntiAliasing, foundRow->antiAliasing);
    applyOptionValue(E_SettingsOption::ViewDistance, foundRow->viewDistance);
    applyOptionValue(E_SettingsOption::TextureQuality, foundRow->textureQuality);
    applyOptionValue(E_SettingsOption::Effects, foundRow->effects);
    applyOptionValue(E_SettingsOption::Reflections, foundRow->reflections);
    applyOptionValue(E_SettingsOption::PostProcessing, foundRow->postProcessing);
    applyOptionValue(E_SettingsOption::LodBias, foundRow->lodBias);
    applyOptionValue(E_SettingsOption::AnisotropicFiltering, foundRow->anisotropicFiltering);
    applyOptionValue(E_SettingsOption::VolumetricFog, foundRow->volumetricFog);
    applyOptionValue(E_SettingsOption::AmbientOcclusion, foundRow->ambientOcclusion);
    applyOptionValue(E_SettingsOption::Bloom, foundRow->bloom);

    // Upscaling before its dependents (Super Resolution, Frame Generation, Sharpening).
    applyOptionValue(E_SettingsOption::Upscaling, foundRow->upscaling);
    applyOptionValue(E_SettingsOption::UpscalingQuality, foundRow->upscalingQuality);

    // Never let a preset turn Frame Generation on for a PC that cannot do it.
    const int32 frameGenValue = isFrameGenerationSupported() ? foundRow->frameGeneration : 0;
    applyOptionValue(E_SettingsOption::FrameGeneration, frameGenValue);
    applyOptionValue(E_SettingsOption::Sharpening, foundRow->sharpening);

    applyOptionValue(E_SettingsOption::RayTracing, foundRow->rayTracing);
    applyOptionValue(E_SettingsOption::MotionBlur, foundRow->motionBlur);
    applyOptionValue(E_SettingsOption::FoliageFadeOut, foundRow->foliageFadeOut);

    // AWAKEN: nothing else applies the engine quality levels set above (open question, Appendix F.1).
    // This call is harmless if the engine already did.
    ApplyNonResolutionSettings();

    SaveSettings();
}

void UAwakenGameUserSettings::applyRecommendedGraphics(){
    const UDA_SettingsConfig* config = getConfig();
    const int32 fallback = (config != nullptr) ? config->fallbackTier : 1;
    applyPreset(benchmarkTier >= 0 ? benchmarkTier : fallback);
}

bool UAwakenGameUserSettings::shouldRunInitialBenchmark() const{
    const UDA_SettingsConfig* config = getConfig();
    const int32 maximum = (config != nullptr) ? config->maximumBenchmarkAttempts : 2;
    return benchmarkTier < 0 && benchmarkAttempts < maximum;
}

// ---------------------------------------------------------------------
// Measures the PC once. Stores a tier on a valid result; leaves benchmarkTier at -1 on an
// invalid one so the caller (runFirstLaunchSetup) decides the fallback. Does not call
// ApplyHardwareBenchmarkResults(): applyPreset is the only thing allowed to set option values
// from a benchmark result.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::runBenchmark(int32 workScale, float cpuMultiplier, float gpuMultiplier){
    RunHardwareBenchmark(workScale, cpuMultiplier, gpuMultiplier);

    const bool benchmarkValid = (GetLastCPUBenchmarkResult() > 0.f) && (GetLastGPUBenchmarkResult() > 0.f);
    if(!benchmarkValid){
        return; // benchmarkTier stays -1; the caller decides the fallback.
    }

    int32 tier = GetOverallScalabilityLevel(); // -1 if the categories disagree, else 0..4

    if(tier < 0){
        // Mixed result: fall back to the WORST category present rather than averaging, so the
        // game never promises more performance than the PC has.
        tier = FMath::Min(GetViewDistanceQuality(),
            FMath::Min(GetAntiAliasingQuality(),
            FMath::Min(GetShadowQuality(),
            FMath::Min(GetGlobalIlluminationQuality(),
            FMath::Min(GetReflectionQuality(),
            FMath::Min(GetPostProcessingQuality(),
            FMath::Min(GetTextureQuality(), GetVisualEffectQuality())))))));
    }

    benchmarkTier = FMath::Clamp(tier, 0, 3); // fold the engine's Cinematic (4) into our Ultra (3)
    benchmarkAttempts = 0;
    SaveSettings();
}

// ---------------------------------------------------------------------
// First-launch entry point, called from the loading cover only when shouldRunInitialBenchmark()
// is true. The attempt count is saved BEFORE the run so a crash or hang during the benchmark
// still counts as an attempt.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::runFirstLaunchSetup(int32 workScale, float cpuMultiplier, float gpuMultiplier){
    benchmarkAttempts++;
    SaveSettings();

    runBenchmark(workScale, cpuMultiplier, gpuMultiplier);

    // Medium (1) is the failure fallback.
    const UDA_SettingsConfig* config = getConfig();
    const int32 fallback = (config != nullptr) ? config->fallbackTier : 1;
    applyPreset(benchmarkTier >= 0 ? benchmarkTier : fallback);
}

// AWAKEN: dev command support only.
void UAwakenGameUserSettings::resetBenchmarkState(){
    benchmarkTier = -1;
    benchmarkAttempts = 0;
    SaveSettings();
}

// ---------------------------------------------------------------------
// Monitor Select.
//
// getMonitorNames(): documented 5.8 API (FDisplayMetrics::RebuildDisplayMetrics and
// FMonitorInfo::FriendlyName). The old name FDisplayMetrics::GetDisplayMetrics was REMOVED in
// 5.8 and fails to compile; RebuildDisplayMetrics is its documented
// replacement with the same signature. FriendlyName was added in 5.8 because ::Name is not
// presentable.
//
// setActiveMonitor(): UNVERIFIED, never compiled or run on two
// monitors. UGameUserSettings has no public SetDisplayIndex or SetDisplayID setter, only getters.
// The 5.8 multi-monitor change added the r.SetRes.MonitorIndex console variable as the
// counterpart of r.SetRes for choosing a monitor, and the engine writes DisplayIndex and
// DisplayID into the user settings once the window has actually moved (after a drag or an
// Alt+Enter), not necessarily the moment the variable is set. Before treating Monitor Select as
// done: compile, run with two or more monitors, confirm the window moves, and confirm
// GetDisplayIndex() reflects it. If it does not move: SWindow::MoveWindowTo() through
// GEngine->GameViewport->GetWindow() (Slate and ApplicationCore).
// ---------------------------------------------------------------------
TArray<FString> UAwakenGameUserSettings::getMonitorNames() const{
    FDisplayMetrics metrics;
    FDisplayMetrics::RebuildDisplayMetrics(metrics);
    TArray<FString> names;
    names.Reserve(metrics.MonitorInfo.Num());
    for(const FMonitorInfo& monitor : metrics.MonitorInfo){
        names.Add(monitor.FriendlyName.IsEmpty() ? monitor.Name : monitor.FriendlyName);
    }
    return names;
}

void UAwakenGameUserSettings::setActiveMonitor(int32 monitorIndex){
    FDisplayMetrics metrics;
    FDisplayMetrics::RebuildDisplayMetrics(metrics);
    if(!metrics.MonitorInfo.IsValidIndex(monitorIndex)){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Settings: setActiveMonitor: index %d out of range (%d monitors found)"), *getUIRoleName(nullptr), monitorIndex, metrics.MonitorInfo.Num());
        return;
    }
    setCvarInt(TEXT("r.SetRes.MonitorIndex"), monitorIndex);
    ApplyResolutionSettings(false);
}

int32 UAwakenGameUserSettings::getActiveMonitorIndex() const{
    return GetDisplayIndex();
}

TArray<FIntPoint> UAwakenGameUserSettings::getSupportedResolutionList() const{
    TArray<FIntPoint> list;
    UKismetSystemLibrary::GetSupportedFullscreenResolutions(list);
    return list;
}

// AWAKEN: the risky rows (Step 13.6).
void UAwakenGameUserSettings::beginRiskyChange(E_RiskyChange kind, int32 newValue){
    if(pendingRisky.kind != E_RiskyChange::None){
        discardRiskyChange();   // two pending changes never exist at once
    }
    pendingRisky.kind = kind;
    pendingRisky.previousMonitorIndex = GetDisplayIndex();
    pendingRisky.previousHdr = IsHDREnabled();
    // UGameUserSettings::GetCurrentHDRDisplayNits() returns 0 when HDR is off; 1000 is the engine's default nit level.
    const int32 currentHdrNits = GetCurrentHDRDisplayNits();
    pendingRisky.previousHdrNits = currentHdrNits > 0 ? currentHdrNits : 1000;
    switch(kind){
        case E_RiskyChange::ScreenMode:
            SetFullscreenMode(static_cast<EWindowMode::Type>(newValue));
            ApplyResolutionSettings(false);
            break;
        case E_RiskyChange::Resolution:{
            const TArray<FIntPoint> list = getSupportedResolutionList();
            if(list.IsValidIndex(newValue)){
                SetScreenResolution(list[newValue]);
                ApplyResolutionSettings(false);
            }
            break;
        }
        case E_RiskyChange::Monitor:
            setActiveMonitor(newValue);
            break;
        case E_RiskyChange::Hdr:
            EnableHDRDisplayOutput(newValue > 0, GetCurrentHDRDisplayNits() > 0 ? GetCurrentHDRDisplayNits() : 1000);
            break;
        default:
            break;
    }
}

void UAwakenGameUserSettings::keepRiskyChange(){
    if(pendingRisky.kind == E_RiskyChange::ScreenMode || pendingRisky.kind == E_RiskyChange::Resolution){
        ConfirmVideoMode();
    }
    pendingRisky = FS_PendingRiskyChange();
    SaveSettings();     // raises Settings.Changed
}

void UAwakenGameUserSettings::discardRiskyChange(){
    switch(pendingRisky.kind){
        case E_RiskyChange::ScreenMode:
        case E_RiskyChange::Resolution:
            RevertVideoMode();
            break;
        case E_RiskyChange::Monitor:
            setActiveMonitor(pendingRisky.previousMonitorIndex);
            break;
        case E_RiskyChange::Hdr:
            EnableHDRDisplayOutput(pendingRisky.previousHdr, pendingRisky.previousHdrNits);
            break;
        default:
            break;
    }
    pendingRisky = FS_PendingRiskyChange();
}

// ---------------------------------------------------------------------
// The Awaken additions: single-number values, Settings.Changed, the saved language and device.
// ---------------------------------------------------------------------
void UAwakenGameUserSettings::ensureStorage(){
    const UDA_SettingsConfig* config = getConfig();
    const int32 count = static_cast<int32>(E_SettingsValue::Count);
    while(numberValues.Num() < count){
        const FS_SettingsValueRange* range = (config != nullptr) ? config->findRange(static_cast<E_SettingsValue>(numberValues.Num())) : nullptr;
        numberValues.Add(range != nullptr ? range->defaultValue : 0.0f);
    }
}

float UAwakenGameUserSettings::getValue(E_SettingsValue value) const{
    const int32 index = static_cast<int32>(value);
    if(numberValues.IsValidIndex(index)){
        return numberValues[index];
    }
    const UDA_SettingsConfig* config = getConfig();
    const FS_SettingsValueRange* range = (config != nullptr) ? config->findRange(value) : nullptr;
    return range != nullptr ? range->defaultValue : 0.0f;
}

void UAwakenGameUserSettings::setValue(E_SettingsValue value, float newValue, bool commit){
    ensureStorage();
    const UDA_SettingsConfig* config = getConfig();
    const FS_SettingsValueRange* range = (config != nullptr) ? config->findRange(value) : nullptr;
    if(range != nullptr){
        // The lower limit of the screen effect intensity is above zero here (B17 3.13).
        newValue = FMath::Clamp(newValue, range->minimum, range->maximum);
    }
    numberValues[static_cast<int32>(value)] = newValue;
    if(commit){
        SaveSettings();     // raises Settings.Changed
    }else{
        broadcastChanged(); // a slider being dragged: tell the others, do not write the disk
    }
}

void UAwakenGameUserSettings::resetValue(E_SettingsValue value){
    const UDA_SettingsConfig* config = getConfig();
    const FS_SettingsValueRange* range = (config != nullptr) ? config->findRange(value) : nullptr;
    setValue(value, range != nullptr ? range->defaultValue : 0.0f, true);
}

void UAwakenGameUserSettings::setOutputDeviceId(const FString& deviceId){
    outputDeviceId = deviceId;
    SaveSettings();
}

void UAwakenGameUserSettings::setCultureName(const FString& culture){
    cultureName = culture;
    SaveSettings();
}

// Every save raises Settings.Changed once. The panels call SaveSettings after
// each change, so Graphics needs no new node. The engine's own ApplySettings also saves, so a
// Settings.Changed may arrive without a player change: every reader only re-reads its values
// (no payload, D-3), so an extra message is harmless.
void UAwakenGameUserSettings::SaveSettings(){
    Super::SaveSettings();
    broadcastChanged();
}

void UAwakenGameUserSettings::broadcastChanged() const{
    if(GEngine == nullptr){
        return;
    }
    UGameInstance* gameInstance = GEngine->GetWorldContexts().Num() > 0 ? GEngine->GetWorldContexts()[0].OwningGameInstance : nullptr;
    if(gameInstance == nullptr){
        return;
    }
    UGameplayMessageSubsystem* router = gameInstance->GetSubsystem<UGameplayMessageSubsystem>();
    if(router == nullptr){
        return;
    }
    FS_SettingsChangedMessage message;
    router->BroadcastMessage(T_Settings_Changed, message);
}
