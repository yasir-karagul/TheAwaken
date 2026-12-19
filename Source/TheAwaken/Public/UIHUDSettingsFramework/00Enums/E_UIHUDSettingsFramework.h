#pragma once

#include "CoreMinimal.h"
#include "E_UIHUDSettingsFramework.generated.h"


// Small, closed, ordinal sets that drive code branching (Doc02 3).
// E_UIInputMode is the spec's list (B17 4). The other three are GUIDE CHOICE (PROPOSED), decision D-1.

UENUM(BlueprintType)
enum class E_UILayer : uint8{
    Loading,
    Menu,
    Hud,
    Screen,
    Overlay
};

// The three pages of the field tablet (v5, Step 2.1), in the order they sit on the tablet.
UENUM(BlueprintType)
enum class E_TabletPage : uint8{
    Blueprints,
    Map,
    Settings
};

// What a tablet page key does (v5, Step 5.5): nothing, open the tablet or switch its page, or lower it.
UENUM(BlueprintType)
enum class E_TabletKeyAction : uint8{
    Ignore,
    OpenOrSwitch,
    Lower
};

UENUM(BlueprintType)
enum class E_UIInputMode : uint8{
    Gameplay,
    Build,
    Screen,
    Dialogue,
    Menu,
    Scene,
    Loading
};

UENUM(BlueprintType)
enum class E_HUDVisibilityRule : uint8{
    Always,
    WhenChanged,
    WhenBelowFull,
    WhileActive
};

// Listed in the default display order, so the fallback of getNoticeOrder (the ordinal)
// gives the same order as the data (noticeOrderByKind in DA_UIConfig).
UENUM(BlueprintType)
enum class E_UINoticeKind : uint8{
    SaveFailed,
    Refusal,
    WorldOlderThanCharacter,
    ItemDidNotFit,
    Unlocked,
    SaveSucceeded
};

// The order and the numbers are the fixed option numbers (0 to 20). The Blueprint rows pass these
// values and the preset table is read in this order, so NEVER reorder or insert.
// Add new values after FoliageFadeOut and before Count.
// A native enum: C++ and Blueprints use the same type.
UENUM(BlueprintType)
enum class E_SettingsOption : uint8{
    Overall                 = 0,
    GlobalIllumination      = 1,
    Shadow                  = 2,
    AntiAliasing            = 3  UMETA(DisplayName = "Anti-Aliasing"),
    ViewDistance            = 4,
    TextureQuality          = 5,
    Effects                 = 6,
    Reflections             = 7,
    PostProcessing          = 8,
    LodBias                 = 9  UMETA(DisplayName = "LOD Bias"),
    AnisotropicFiltering    = 10,
    VolumetricFog           = 11,
    AmbientOcclusion        = 12,
    Bloom                   = 13,
    Upscaling               = 14,
    UpscalingQuality        = 15 UMETA(DisplayName = "Super Resolution"),
    FrameGeneration         = 16,
    Sharpening              = 17,
    RayTracing              = 18,
    MotionBlur              = 19,
    FoliageFadeOut          = 20 UMETA(DisplayName = "Foliage Fade-Out"),
    Count                   UMETA(Hidden)
};

// 0 Off, 1 TSR, 2 FSR, 3 DLSS. These numbers are the "Upscaling" row values and the preset
// table values, so keep the order. The FSR console variables are r.FidelityFX.FSR.*, not .FSR3.*.
UENUM(BlueprintType)
enum class E_UpscalingMethod : uint8{
    None    UMETA(DisplayName = "Off"),
    Tsr     UMETA(DisplayName = "TSR"),
    Fsr     UMETA(DisplayName = "FSR"),
    Dlss    UMETA(DisplayName = "DLSS")
};

// Values stored as one number each (bools are 0 or 1): volumes, grade, comfort, gamepad.
// One array in the settings class and one range table in data. New values go before Count.
UENUM(BlueprintType)
enum class E_SettingsValue : uint8{
    VolumeMaster,
    VolumeMusic,
    VolumeEffects,
    VolumeVoice,
    VolumeAmbient,
    Brightness,
    Saturation,
    Contrast,
    HideHud,
    ScreenEffectIntensity,
    CameraShakeScale,
    HeadBobScale,
    FieldOfView,
    PressOnceInsteadOfHold,
    SubtitlesEnabled,
    StickDeadzone,
    LookSensitivityGamepad,
    InvertLookY,
    VibrationEnabled,
    Count UMETA(Hidden)
};

// The rows whose change can leave the window unreachable (Step 13.6).
UENUM(BlueprintType)
enum class E_RiskyChange : uint8{
    None,
    ScreenMode,
    Resolution,
    Monitor,
    Hdr
};
