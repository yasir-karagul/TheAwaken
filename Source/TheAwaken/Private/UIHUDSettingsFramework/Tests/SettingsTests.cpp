#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "HAL/IConsoleManager.h"
#include "Engine/DataTable.h"
#include "UIHUDSettingsFramework/AwakenGameUserSettings.h"
#include "UIHUDSettingsFramework/DA_SettingsConfig.h"
#include "UIHUDSettingsFramework/AwakenUISettings.h"

// Settings tests (Doc B22 3.7): RangeClamp (tier 1), PresetTable and UpscalerRules (tier 2).

static const UDA_SettingsConfig* loadSettingsConfig(){
    const UAwakenUISettings* uiSettings = GetDefault<UAwakenUISettings>();
    return (uiSettings != nullptr) ? uiSettings->settingsConfig.LoadSynchronous() : nullptr;
}

// ---------------------------------------------------------------------------
// Awaken.Settings.RangeClamp
// setValue with values below, inside and above each range: every value is clamped; ScreenEffectIntensity can
// never reach 0; camera shake and head bob can.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAwakenSettingsRangeClampTest, "Awaken.Settings.RangeClamp", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FAwakenSettingsRangeClampTest::RunTest(const FString& parameters){
    const UDA_SettingsConfig* config = loadSettingsConfig();
    if(config == nullptr){
        AddError(TEXT("DA_SettingsConfig is not set in Project Settings > Awaken > UI"));
        return false;
    }
    UAwakenGameUserSettings* settings = NewObject<UAwakenGameUserSettings>(GetTransientPackage());
    if(settings == nullptr){
        AddError(TEXT("could not create a settings object"));
        return false;
    }

    for(int32 index = 0; index < config->valueRanges.Num(); index++){
        const FS_SettingsValueRange& range = config->valueRanges[index];
        const float span = FMath::Max(range.maximum - range.minimum, 1.0f);

        // commit == false: no disk write.
        settings->setValue(range.value, range.minimum - span, false);
        TestEqual(*FString::Printf(TEXT("value %d below the range is raised to the minimum"), static_cast<int32>(range.value)), settings->getValue(range.value), range.minimum);

        settings->setValue(range.value, range.maximum + span, false);
        TestEqual(*FString::Printf(TEXT("value %d above the range is lowered to the maximum"), static_cast<int32>(range.value)), settings->getValue(range.value), range.maximum);

        const float inside = range.minimum + (range.maximum - range.minimum) * 0.5f;
        settings->setValue(range.value, inside, false);
        TestEqual(*FString::Printf(TEXT("value %d inside the range is kept"), static_cast<int32>(range.value)), settings->getValue(range.value), inside);
    }

    const FS_SettingsValueRange* effect = config->findRange(E_SettingsValue::ScreenEffectIntensity);
    if(effect != nullptr){
        TestTrue(TEXT("the screen effect intensity minimum is above zero"), effect->minimum > 0.0f);
        settings->setValue(E_SettingsValue::ScreenEffectIntensity, 0.0f, false);
        TestTrue(TEXT("the screen effect intensity can never reach zero"), settings->getValue(E_SettingsValue::ScreenEffectIntensity) > 0.0f);
    }else{
        AddError(TEXT("valueRanges has no row for ScreenEffectIntensity"));
    }

    const FS_SettingsValueRange* shake = config->findRange(E_SettingsValue::CameraShakeScale);
    if(shake != nullptr){
        TestEqual(TEXT("camera shake may be set to zero"), shake->minimum, 0.0f);
    }else{
        AddError(TEXT("valueRanges has no row for CameraShakeScale"));
    }
    const FS_SettingsValueRange* bob = config->findRange(E_SettingsValue::HeadBobScale);
    if(bob != nullptr){
        TestEqual(TEXT("head bob may be set to zero"), bob->minimum, 0.0f);
    }else{
        AddError(TEXT("valueRanges has no row for HeadBobScale"));
    }
    return true;
}

// ---------------------------------------------------------------------------
// Awaken.Settings.PresetTable
// All 8 rows exist (tier 0 to 3, with and without DLSS); every column equals the table of Step 13.3; the row
// names are the eight names RefreshOverall reads.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAwakenSettingsPresetTableTest, "Awaken.Settings.PresetTable", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace{
    struct FPresetExpectation{
        const TCHAR* rowName;
        int32 tier;
        bool dlss;
        int32 upscaling;
        int32 superResolution;
        int32 frameGeneration;
        int32 sharpening;
        int32 rayTracing;
    };
}

bool FAwakenSettingsPresetTableTest::RunTest(const FString& parameters){
    const UDA_SettingsConfig* config = loadSettingsConfig();
    UDataTable* table = (config != nullptr) ? config->graphicsPresets.LoadSynchronous() : nullptr;
    if(table == nullptr){
        AddError(TEXT("DT_GraphicsPresets is not set in DA_SettingsConfig"));
        return false;
    }

    const FPresetExpectation expected[] = {
        { TEXT("Low_NoDLSS"),    0, false, 0, 2, 0, 0, 0 },
        { TEXT("Medium_NoDLSS"), 1, false, 0, 2, 0, 0, 0 },
        { TEXT("High_NoDLSS"),   2, false, 2, 2, 0, 0, 1 },
        { TEXT("Ultra_NoDLSS"),  3, false, 2, 3, 0, 0, 1 },
        { TEXT("Low_DLSS"),      0, true,  0, 2, 0, 0, 0 },
        { TEXT("Medium_DLSS"),   1, true,  0, 2, 0, 0, 0 },
        { TEXT("High_DLSS"),     2, true,  3, 2, 0, 1, 1 },
        { TEXT("Ultra_DLSS"),    3, true,  3, 3, 1, 2, 1 }
    };

    TestEqual(TEXT("the table has exactly 8 rows"), table->GetRowNames().Num(), 8);

    for(int32 index = 0; index < 8; index++){
        const FPresetExpectation& want = expected[index];
        const FS_GraphicsPresetRow* row = table->FindRow<FS_GraphicsPresetRow>(FName(want.rowName), TEXT("PresetTable test"), false);
        if(row == nullptr){
            AddError(FString::Printf(TEXT("row %s is missing"), want.rowName));
            continue;
        }
        const FString name = want.rowName;
        TestEqual(*(name + TEXT(": tier")), row->tier, want.tier);
        TestEqual(*(name + TEXT(": dlssVariant")), row->dlssVariant, want.dlss);

        // Every column that follows the tier holds the tier number.
        TestEqual(*(name + TEXT(": globalIllumination")), row->globalIllumination, want.tier);
        TestEqual(*(name + TEXT(": shadow")), row->shadow, want.tier);
        TestEqual(*(name + TEXT(": antiAliasing")), row->antiAliasing, want.tier);
        TestEqual(*(name + TEXT(": viewDistance")), row->viewDistance, want.tier);
        TestEqual(*(name + TEXT(": textureQuality")), row->textureQuality, want.tier);
        TestEqual(*(name + TEXT(": effects")), row->effects, want.tier);
        TestEqual(*(name + TEXT(": reflections")), row->reflections, want.tier);
        TestEqual(*(name + TEXT(": postProcessing")), row->postProcessing, want.tier);
        TestEqual(*(name + TEXT(": lodBias")), row->lodBias, want.tier);
        TestEqual(*(name + TEXT(": anisotropicFiltering")), row->anisotropicFiltering, want.tier);
        TestEqual(*(name + TEXT(": volumetricFog")), row->volumetricFog, want.tier);
        TestEqual(*(name + TEXT(": ambientOcclusion")), row->ambientOcclusion, want.tier);
        TestEqual(*(name + TEXT(": bloom")), row->bloom, want.tier);
        TestEqual(*(name + TEXT(": motionBlur")), row->motionBlur, want.tier);
        TestEqual(*(name + TEXT(": foliageFadeOut")), row->foliageFadeOut, want.tier);

        // The columns that differ by row.
        TestEqual(*(name + TEXT(": upscaling")), row->upscaling, want.upscaling);
        TestEqual(*(name + TEXT(": upscalingQuality")), row->upscalingQuality, want.superResolution);
        TestEqual(*(name + TEXT(": frameGeneration")), row->frameGeneration, want.frameGeneration);
        TestEqual(*(name + TEXT(": sharpening")), row->sharpening, want.sharpening);
        TestEqual(*(name + TEXT(": rayTracing")), row->rayTracing, want.rayTracing);
    }

    // applyPreset finds a row by tier and dlssVariant: every pair must be found exactly once.
    for(int32 tier = 0; tier < 4; tier++){
        for(int32 variant = 0; variant < 2; variant++){
            int32 matches = 0;
            for(int32 index = 0; index < 8; index++){
                if(expected[index].tier == tier && expected[index].dlss == (variant == 1)){
                    const FS_GraphicsPresetRow* row = table->FindRow<FS_GraphicsPresetRow>(FName(expected[index].rowName), TEXT("PresetTable test"), false);
                    if(row != nullptr && row->tier == tier && row->dlssVariant == (variant == 1)){
                        matches++;
                    }
                }
            }
            TestEqual(*FString::Printf(TEXT("tier %d, dlss %d is found exactly once"), tier, variant), matches, 1);
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// Awaken.Settings.UpscalerRules
// The canonical quality indices map to each backend's own order; switching method turns the other two off;
// frame generation and sharpening follow their rules. Console variables are read back through the console
// manager. A variable that does not exist (a plugin that is not enabled) is skipped with a warning.
// ---------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAwakenSettingsUpscalerRulesTest, "Awaken.Settings.UpscalerRules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace{
    IConsoleVariable* findVariable(const TCHAR* name){
        return IConsoleManager::Get().FindConsoleVariable(name);
    }
}

bool FAwakenSettingsUpscalerRulesTest::RunTest(const FString& parameters){
    UAwakenGameUserSettings* settings = NewObject<UAwakenGameUserSettings>(GetTransientPackage());
    if(settings == nullptr){
        AddError(TEXT("could not create a settings object"));
        return false;
    }

    // Remember the variables this test touches, so the machine's own values come back at the end.
    const TCHAR* touched[] = {
        TEXT("r.ScreenPercentage"), TEXT("r.AntiAliasingMethod"), TEXT("r.FidelityFX.FSR.Enabled"),
        TEXT("r.FidelityFX.FSR.QualityMode"), TEXT("r.NGX.DLSS.Enable"), TEXT("r.NGX.DLSS.Quality"),
        TEXT("r.NIS.Upscaling"), TEXT("r.NIS.Enable"), TEXT("r.NIS.Sharpness"),
        TEXT("r.Streamline.DLSSG.Enable"), TEXT("r.VSync") };
    TMap<FString, FString> saved;
    for(int32 index = 0; index < UE_ARRAY_COUNT(touched); index++){
        IConsoleVariable* variable = findVariable(touched[index]);
        if(variable != nullptr){
            saved.Add(touched[index], variable->GetString());
        }
    }

    // TSR: r.ScreenPercentage 50, 50, 67, 67, 100.
    {
        settings->setUpscalingMethod(E_UpscalingMethod::Tsr);
        const float expectedPercent[] = { 50.0f, 50.0f, 67.0f, 67.0f, 100.0f };
        IConsoleVariable* variable = findVariable(TEXT("r.ScreenPercentage"));
        if(variable != nullptr){
            for(int32 canonical = 0; canonical < 5; canonical++){
                settings->setUpscalingQuality(canonical);
                TestEqual(*FString::Printf(TEXT("TSR canonical %d"), canonical), variable->GetFloat(), expectedPercent[canonical]);
            }
        }else{
            AddWarning(TEXT("r.ScreenPercentage not found: TSR mapping skipped"));
        }
    }

    // FSR: r.FidelityFX.FSR.QualityMode 4, 3, 2, 1, 0.
    {
        settings->setUpscalingMethod(E_UpscalingMethod::Fsr);
        const int32 expectedMode[] = { 4, 3, 2, 1, 0 };
        IConsoleVariable* variable = findVariable(TEXT("r.FidelityFX.FSR.QualityMode"));
        if(variable != nullptr){
            for(int32 canonical = 0; canonical < 5; canonical++){
                settings->setUpscalingQuality(canonical);
                TestEqual(*FString::Printf(TEXT("FSR canonical %d"), canonical), variable->GetInt(), expectedMode[canonical]);
            }
        }else{
            AddWarning(TEXT("r.FidelityFX.FSR.QualityMode not found (is the FSR plugin enabled?): FSR mapping skipped"));
        }
        IConsoleVariable* enabled = findVariable(TEXT("r.FidelityFX.FSR.Enabled"));
        if(enabled != nullptr){
            TestEqual(TEXT("FSR is on when FSR is chosen"), enabled->GetInt(), 1);
        }
        IConsoleVariable* nisUpscaling = findVariable(TEXT("r.NIS.Upscaling"));
        if(nisUpscaling != nullptr){
            TestEqual(TEXT("NIS as a spatial upscaler is off when FSR is chosen"), nisUpscaling->GetInt(), 0);
        }
        IConsoleVariable* dlssEnabled = findVariable(TEXT("r.NGX.DLSS.Enable"));
        if(dlssEnabled != nullptr){
            TestEqual(TEXT("DLSS is off when FSR is chosen"), dlssEnabled->GetInt(), 0);
        }
    }

    // Switching back to TSR turns FSR and DLSS off and writes r.NIS.Upscaling 0.
    {
        settings->setUpscalingMethod(E_UpscalingMethod::Tsr);
        IConsoleVariable* fsrEnabled = findVariable(TEXT("r.FidelityFX.FSR.Enabled"));
        if(fsrEnabled != nullptr){
            TestEqual(TEXT("FSR is off when TSR is chosen"), fsrEnabled->GetInt(), 0);
        }
        IConsoleVariable* nisUpscaling = findVariable(TEXT("r.NIS.Upscaling"));
        if(nisUpscaling != nullptr){
            TestEqual(TEXT("NIS as a spatial upscaler is off when TSR is chosen"), nisUpscaling->GetInt(), 0);
        }
    }

    // Sharpening above 0 turns NIS on only under DLSS.
    {
        settings->setUpscalingMethod(E_UpscalingMethod::Tsr);
        settings->setSharpening(2);
        IConsoleVariable* nisEnable = findVariable(TEXT("r.NIS.Enable"));
        if(nisEnable != nullptr){
            TestEqual(TEXT("sharpening under TSR leaves NIS off"), nisEnable->GetInt(), 0);
        }
    }

    // Frame generation is refused when the hardware cannot do it.
    {
        settings->setFrameGeneration(true);
        if(!settings->isFrameGenerationSupported()){
            TestFalse(TEXT("frame generation is refused when unsupported"), settings->getFrameGeneration());
        }else{
            TestTrue(TEXT("frame generation is accepted when supported"), settings->getFrameGeneration());
            IConsoleVariable* vsync = findVariable(TEXT("r.VSync"));
            if(vsync != nullptr){
                TestEqual(TEXT("frame generation turns VSync off"), vsync->GetInt(), 0);
            }
        }
    }

    // DLSS rules, only on a PC that supports DLSS.
    if(settings->isDlssSupported()){
        settings->setUpscalingMethod(E_UpscalingMethod::Dlss);
        const int32 expectedDlss[] = { 3, 0, 1, 2, 4 };
        IConsoleVariable* variable = findVariable(TEXT("r.NGX.DLSS.Quality"));
        if(variable != nullptr){
            for(int32 canonical = 0; canonical < 5; canonical++){
                settings->setUpscalingQuality(canonical);
                TestEqual(*FString::Printf(TEXT("DLSS canonical %d"), canonical), variable->GetInt(), expectedDlss[canonical]);
            }
        }
        settings->setSharpening(2);
        IConsoleVariable* nisEnable = findVariable(TEXT("r.NIS.Enable"));
        if(nisEnable != nullptr){
            TestEqual(TEXT("sharpening under DLSS turns NIS on"), nisEnable->GetInt(), 1);
        }
        settings->setUpscalingMethod(E_UpscalingMethod::Tsr);
        TestFalse(TEXT("leaving DLSS turns frame generation off"), settings->getFrameGeneration());
        if(nisEnable != nullptr){
            TestEqual(TEXT("leaving DLSS turns NIS off"), nisEnable->GetInt(), 0);
        }
    }else{
        AddWarning(TEXT("DLSS is not supported on this PC: the DLSS rules were skipped"));
    }

    // Put the machine's values back.
    for(const TPair<FString, FString>& pair : saved){
        IConsoleVariable* variable = findVariable(*pair.Key);
        if(variable != nullptr){
            variable->Set(*pair.Value, ECVF_SetByGameSetting);
        }
    }
    return true;
}

#endif
