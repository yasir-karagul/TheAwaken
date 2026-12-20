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
class UTexture2D;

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

    // v5 (Step 5.2): IA_OpenBlueprints, the B key. Opens the field tablet on the Blueprints page.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")
    TSoftObjectPtr<UInputAction> openBlueprintsAction;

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

    // How often the HUD reads the hunger and thirst values (Step 7.11). The survival code announces only tier changes,
    // and the two meter rings follow the value one point at a time.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="HUD", meta=(ClampMin="0.1"))
    float survivalPollSeconds = 0.5f;

    // ---- The minimap (Step 7.13). PROPOSED starting values, tuned later ----
    // How far the map sees, from the player to the edge of the circle, in metres.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Minimap", meta=(ClampMin="10.0"))
    float minimapRangeMeters = 150.0f;

    // The ground picture is a square texture of this many texels (a circle is cut out of it). 64 texels over 300 m is about 4.7 m per texel.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Minimap", meta=(ClampMin="16", ClampMax="512"))
    int32 minimapTextureSize = 64;

    // The picture is redrawn only after the player moved this far, or when a water body streamed in or out.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Minimap", meta=(ClampMin="0.5"))
    float minimapRedrawDistanceMeters = 4.0f;

    // How often the arrow and the friend rings are updated (a short low-rate timer, Doc02 5).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Minimap", meta=(ClampMin="0.03"))
    float minimapRefreshSeconds = 0.1f;

    // The world yaw (degrees) that points up on the map. 0 means world +X is north and +Y is east. A yaw of 0 on the arrow points up.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Minimap")
    float minimapNorthYawDegrees = 0.0f;

    // Friend rings: 9 units across, 6 when the friend is out of range, pinned at this share of the radius (66 of 70 in the design).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Minimap", meta=(ClampMin="1.0"))
    float minimapFriendSize = 9.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Minimap", meta=(ClampMin="1.0"))
    float minimapFriendFarSize = 6.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Minimap", meta=(ClampMin="0.5", ClampMax="1.0"))
    float minimapRimFraction = 0.943f;

    // The size of Canvas_Friends in design units. Used only until the canvas has been laid out.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Minimap", meta=(ClampMin="1.0"))
    float minimapCanvasFallbackSize = 140.0f;

    // T_UI_HUD_FriendRing (a hollow ring). The ring takes the colour below.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Minimap")
    TSoftObjectPtr<UTexture2D> minimapFriendTexture;

    // HUD_Text, #C9C2B6.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Minimap")
    FColor minimapMarkerColor = FColor(0xC9, 0xC2, 0xB6);

    // Colours of the ground picture, by Environment.Ground.* tag. A tag with no entry uses the built-in stand-in colour
    // (grass, mountain, lake and river, sea). Stand-ins of the preview page, not decided.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Minimap")
    TMap<FGameplayTag, FColor> minimapGroundColors;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Minimap")
    FColor minimapDefaultGroundColor = FColor(0x2A, 0x2F, 0x2A);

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
