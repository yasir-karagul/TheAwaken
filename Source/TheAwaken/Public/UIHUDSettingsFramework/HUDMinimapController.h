#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "TimerManager.h"
#include "HUDMinimapController.generated.h"

class UImage;
class UCanvasPanel;
class UTexture2D;
class UUserWidget;
class UDA_UIConfig;

// Step 7.13: the logic of the minimap inside the big ring. North is fixed up, there is no zoom and no control.
// It is a plain helper object, NOT a widget parent, so WBP_HUD_Minimap stays a child of WBP_HUD_ElementBase (it needs that parent for the
// opacity and the warning event). The widget makes one of these in Event Construct, calls start with its three parts, and calls stop in
// Event Destruct.
// The ground picture is one small runtime texture (a circle, transparent outside), redrawn only when the player has moved a few metres.
// The arrow turns with the player's view. Friends are hollow rings; a friend out of range is pinned to the rim in his direction.
UCLASS(BlueprintType)
class THEAWAKEN_API UHUDMinimapController : public UObject{
    GENERATED_BODY()

public:
    // owner: the widget (self). The three images and the canvas are the three parts of Step 7.13 (Img_Map, Img_PlayerArrow, Canvas_Friends).
    UFUNCTION(BlueprintCallable, Category="HUD|Minimap")
    void start(UUserWidget* owner, UImage* inMapImage, UImage* inPlayerArrow, UCanvasPanel* inFriendsCanvas);

    UFUNCTION(BlueprintCallable, Category="HUD|Minimap")
    void stop();

    // Pure rule, so it can be tested without a world. offsetCm is friend minus player in world space (X, Y). northYawDegrees is the world yaw
    // that points up on the map. Returns the marker centre in canvas pixels (the canvas centre is canvasSize / 2); pinned is true when the
    // marker sits on the rim (out of range or inside the rim band), outOfRange when the friend is beyond the range.
    static FVector2D computeMarkerPosition(const FVector2D& offsetCm, float northYawDegrees, float rangeCm, float canvasSize, float rimFraction, bool& pinned, bool& outOfRange);

private:
    void refresh();
    void redrawGround(const FVector& center, const UDA_UIConfig* config);
    void updateFriends(const FVector& playerLocation, const UDA_UIConfig* config);

    UPROPERTY(Transient)
    TObjectPtr<UUserWidget> ownerWidget;

    UPROPERTY(Transient)
    TObjectPtr<UImage> mapImage;

    UPROPERTY(Transient)
    TObjectPtr<UImage> arrowImage;

    UPROPERTY(Transient)
    TObjectPtr<UCanvasPanel> friendsCanvas;

    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> mapTexture;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UImage>> friendMarkers;

    FTimerHandle refreshHandle;
    FVector lastDrawCenter = FVector::ZeroVector;
    int32 lastBodyCount = -1;
    int32 textureSize = 0;
    bool hasDrawn = false;
};
