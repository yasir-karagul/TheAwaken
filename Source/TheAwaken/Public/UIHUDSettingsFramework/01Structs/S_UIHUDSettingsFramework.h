#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Misc/Guid.h"
#include "UObject/SoftObjectPtr.h"
#include "UIHUDSettingsFramework/00Enums/E_UIHUDSettingsFramework.h"
#include "Engine/DataTable.h"
#include "InputCoreTypes.h"
#include "S_UIHUDSettingsFramework.generated.h"


// The dynamic (Blueprint) delegates of this framework are declared here, at the top of the S_ file: UHT does not
// register a dynamic delegate that sits alone in a header without a UCLASS/USTRUCT of its own (the same fallback
// D_ItemInventoryFramework.h describes for the Item & Inventory framework).
// For widgets of this framework to follow the manager. Not a second event system for gameplay
// (Doc02 11): gameplay frameworks still use only Gameplay Messages.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_UITopScreenChanged, FGameplayTag, topScreenTag);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_UIInputModeChanged, E_UIInputMode, newMode);
// v5, PROPOSED: the tablet widget follows the page the manager stores (Step 5.5, 10.11). Raised on open and on every page change.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_UITabletPageChanged, E_TabletPage, newPage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_UINoticeShown, FText, lineText);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FD_UINoticeCleared);

// Raised by UAudioOutputDeviceSubsystem when a swap of the output device succeeded.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FD_OutputDeviceSwapped);

// Raised by UControlsSettingsSubsystem after a rebind or a reset, so the Controls tab can rebuild.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FD_ControlsRowsChanged);

class UCommonActivatableWidget;
class UInputMappingContext;

// One row of DA_UIScreenRegistry (B17 3.14).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_UIScreenEntry{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FGameplayTag screenTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TSoftClassPtr<UCommonActivatableWidget> widgetClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    E_UILayer layer = E_UILayer::Screen;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    E_UIInputMode inputMode = E_UIInputMode::Screen;

    // Read only for Screen-layer rows (B17 3.14).
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool allowedWhileIncapacitated = false;

    // An Overlay row with buttons: shows the cursor and turns look off while open.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool takesInput = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool hostOnly = false;

    // GUIDE CHOICE (PROPOSED): the pause menu and the screens opened from it.
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    bool isPauseFamily = false;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_UIOpenScreenMessage{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag screenTag;

    // GUIDE CHOICE (PROPOSED): which container or station. A zero GUID means "no subject".
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGuid subjectId;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_UICloseScreenMessage{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag screenTag;
};

// GUIDE CHOICE (PROPOSED), D-5: fills the spec gap "no message carries a refusal reason to the UI".
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_UIShowRefusalMessage{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag reasonTag;
};

// Payload of Settings.Changed. Empty on purpose (D-3): listeners re-read what they need.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SettingsChangedMessage{
    GENERATED_BODY()
};

// The small internal request the notice queue takes (not the old S_UINotification).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_UINoticeRequest{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    E_UINoticeKind kind = E_UINoticeKind::Refusal;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName textKey;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FGameplayTag reasonTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 count = 1;
};

// The Enhanced Input mapping contexts of one input mode (held by DA_UIConfig).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_UIModeContexts{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    TArray<TSoftObjectPtr<UInputMappingContext>> contexts;
};

// One row of DT_GraphicsOptions: one row per option, 21 rows, in the on-screen order.
// The Blueprint panel reads this table; C++ never does.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_GraphicsOptionRow : public FTableRowBase{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    E_SettingsOption optionType = E_SettingsOption::Overall;

    // Text key of the row label (R10). Never an enum name: enum names cannot be translated.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName labelKey;

    // Option value -> text key of the choice. The keys of this map are 0..N-1 with NO gaps:
    // the value IS the position in the list (Step 13.15). Upscaling: 0 Off, 1 TSR, 2 FSR, 3 DLSS
    // (DLSS stays last, the panel removes key 3 when DLSS is not supported). The Overall row has
    // 0..3 for Low to Ultra and 4 for Custom.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    TMap<int32, FName> option;

    // Used by the panel only when getOptionsValue returns a value that is not in the map.
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 defaultValue = 0;
};

// One row of DT_GraphicsPresets: 8 rows, each tier with and without DLSS.
// Row names: Low_NoDLSS, Medium_NoDLSS, High_NoDLSS, Ultra_NoDLSS, Low_DLSS, Medium_DLSS,
// High_DLSS, Ultra_DLSS (the Blueprint RefreshOverall reads them by name; applyPreset finds a
// row by tier and dlssVariant; both must agree).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_GraphicsPresetRow : public FTableRowBase{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 tier = 0;                 // 0 Low .. 3 Ultra

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    bool dlssVariant = false;       // true: the row used when DLSS is supported

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 globalIllumination = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 shadow = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 antiAliasing = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 viewDistance = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 textureQuality = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 effects = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 reflections = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 postProcessing = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 lodBias = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 anisotropicFiltering = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 volumetricFog = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 ambientOcclusion = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 bloom = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 upscaling = 0;            // 0 Off, 1 TSR, 2 FSR, 3 DLSS

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 upscalingQuality = 2;     // 0 Ultra Performance .. 4 Native

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 frameGeneration = 0;      // 0 Off, 1 On

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 sharpening = 0;           // 0 Off .. 3 High

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 rayTracing = 0;           // 0 Off, 1 On

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 motionBlur = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    int32 foliageFadeOut = 0;
};

// The range, default and label of one single-number value (volumes, grade, comfort, gamepad).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_SettingsValueRange{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    E_SettingsValue value = E_SettingsValue::VolumeMaster;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float minimum = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float maximum = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    float defaultValue = 1.0f;

    // Text key of the row label (R10).
    UPROPERTY(EditAnywhere, BlueprintReadWrite)
    FName labelKey;
};

// The pending change of a risky row, so Discard can put it back.
USTRUCT()
struct THEAWAKEN_API FS_PendingRiskyChange{
    GENERATED_BODY()

    E_RiskyChange kind = E_RiskyChange::None;
    int32 previousMonitorIndex = -1;
    bool previousHdr = false;
    int32 previousHdrNits = 1000;
};

// Messages of the generic confirm overlay (Step 13.7).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_UIShowConfirmMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    int32 requestId = 0;

    UPROPERTY(BlueprintReadWrite)
    FName messageKey;

    // One to three button text keys.
    UPROPERTY(BlueprintReadWrite)
    TArray<FName> buttonKeys;

    // 0 means no timeout.
    UPROPERTY(BlueprintReadWrite)
    float timeoutSeconds = 0.0f;

    // Index of the button that "answers" when the timeout runs out.
    UPROPERTY(BlueprintReadWrite)
    int32 defaultButtonIndex = 0;
};

USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_UIConfirmAnsweredMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadWrite)
    int32 requestId = 0;

    UPROPERTY(BlueprintReadWrite)
    int32 buttonIndex = 0;

    UPROPERTY(BlueprintReadWrite)
    bool timedOut = false;
};

// One row of the Controls tab (Step 13.9).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ControlsRow{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly)
    FName mappingName;

    UPROPERTY(BlueprintReadOnly)
    FName category;

    UPROPERTY(BlueprintReadOnly)
    FName labelKey;

    UPROPERTY(BlueprintReadOnly)
    FKey keyboardKey;

    UPROPERTY(BlueprintReadOnly)
    FKey gamepadKey;
};
