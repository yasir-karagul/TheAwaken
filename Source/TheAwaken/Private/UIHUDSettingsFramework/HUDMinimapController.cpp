#include "UIHUDSettingsFramework/HUDMinimapController.h"
#include "UIHUDSettingsFramework/DA_UIConfig.h"
#include "UIHUDSettingsFramework/AwakenUISettings.h"
#include "UIHUDSettingsFramework/PlayerMapPositionComponent.h"
#include "CosmeticEventsEnvironmentPresentationFramework/WaterRegistrySubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Blueprint/UserWidget.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "TextureResource.h"

namespace{
    const UDA_UIConfig* loadMinimapConfig(){
        const UAwakenUISettings* settings = GetDefault<UAwakenUISettings>();
        return (settings != nullptr) ? settings->config.LoadSynchronous() : nullptr;
    }

    // The stand-in colours of the preview page. Data overrides them (DA_UIConfig.minimapGroundColors).
    FColor fallbackGroundColor(const FGameplayTag& tag, const UDA_UIConfig* config){
        if(config != nullptr){
            if(const FColor* found = config->minimapGroundColors.Find(tag)){
                return *found;
            }
        }
        if(tag == T_Environment_Ground_Grass.GetTag()){
            return FColor(0x34, 0x40, 0x2F);
        }
        if(tag == T_Environment_Ground_Mountain.GetTag()){
            return FColor(0x5B, 0x5F, 0x5D);
        }
        if(tag == T_Environment_Ground_Lake.GetTag() || tag == T_Environment_Ground_River.GetTag()){
            return FColor(0x3C, 0x66, 0x70);
        }
        if(tag == T_Environment_Ground_Sea.GetTag()){
            return FColor(0x2F, 0x55, 0x60);
        }
        return (config != nullptr) ? config->minimapDefaultGroundColor : FColor(0x2A, 0x2F, 0x2A);
    }
}

void UHUDMinimapController::start(UUserWidget* owner, UImage* inMapImage, UImage* inPlayerArrow, UCanvasPanel* inFriendsCanvas){
    stop();
    ownerWidget = owner;
    mapImage = inMapImage;
    arrowImage = inPlayerArrow;
    friendsCanvas = inFriendsCanvas;
    hasDrawn = false;
    lastBodyCount = -1;
    textureSize = 0;
    if(ownerWidget == nullptr || ownerWidget->GetWorld() == nullptr){
        return;
    }
    const UDA_UIConfig* config = loadMinimapConfig();
    const float seconds = (config != nullptr) ? config->minimapRefreshSeconds : 0.1f;
    ownerWidget->GetWorld()->GetTimerManager().SetTimer(refreshHandle, this, &UHUDMinimapController::refresh, seconds, true);
}

void UHUDMinimapController::stop(){
    if(ownerWidget != nullptr && ownerWidget->GetWorld() != nullptr){
        ownerWidget->GetWorld()->GetTimerManager().ClearTimer(refreshHandle);
    }
    for(const TPair<int32, TObjectPtr<UImage>>& pair : friendMarkers){
        if(pair.Value != nullptr){
            pair.Value->RemoveFromParent();
        }
    }
    friendMarkers.Reset();
    ownerWidget = nullptr;
    mapImage = nullptr;
    arrowImage = nullptr;
    friendsCanvas = nullptr;
}

FVector2D UHUDMinimapController::computeMarkerPosition(const FVector2D& offsetCm, float northYawDegrees, float rangeCm, float canvasSize, float rimFraction, bool& pinned, bool& outOfRange){
    // World X and Y, turned so that northYawDegrees points up. On the map right is +Y turned the same way, up is +X.
    const FVector rotated = FVector(offsetCm.X, offsetCm.Y, 0.0f).RotateAngleAxis(-northYawDegrees, FVector::UpVector);
    const FVector2D screen(rotated.Y, -rotated.X);
    const float half = canvasSize * 0.5f;
    const float rim = half * rimFraction;
    const float distance = screen.Size();
    outOfRange = distance > rangeCm;

    float radius = (rangeCm > KINDA_SMALL_NUMBER) ? (distance / rangeCm) * half : 0.0f;
    pinned = radius >= rim;
    radius = FMath::Min(radius, rim);
    const FVector2D direction = (distance > KINDA_SMALL_NUMBER) ? (screen / distance) : FVector2D(0.0, -1.0);
    return FVector2D(half, half) + direction * radius;
}

void UHUDMinimapController::refresh(){
    const UDA_UIConfig* config = loadMinimapConfig();
    if(ownerWidget == nullptr){
        return;
    }
    APlayerController* controller = ownerWidget->GetOwningPlayer();
    const APawn* pawn = (controller != nullptr) ? controller->GetPawn() : nullptr;
    if(config == nullptr || pawn == nullptr || !ownerWidget->IsVisible()){
        return;
    }
    const FVector location = pawn->GetActorLocation();

    // The arrow turns with the view, the map does not turn (north stays up).
    if(arrowImage != nullptr){
        arrowImage->SetRenderTransformAngle(controller->GetControlRotation().Yaw - config->minimapNorthYawDegrees);
    }

    // The ground picture is redrawn only after the player has moved a few metres, or when a water body streamed in or out.
    const UWaterRegistrySubsystem* water = UWaterRegistrySubsystem::get(ownerWidget);
    const int32 bodyCount = (water != nullptr) ? water->getBodies().Num() : 0;
    const float redrawCm = config->minimapRedrawDistanceMeters * 100.0f;
    if(!hasDrawn || bodyCount != lastBodyCount || FVector::DistSquared2D(location, lastDrawCenter) >= FMath::Square(redrawCm)){
        redrawGround(location, config);
        lastDrawCenter = location;
        lastBodyCount = bodyCount;
        hasDrawn = true;
    }

    updateFriends(location, config);
}

void UHUDMinimapController::redrawGround(const FVector& center, const UDA_UIConfig* config){
    const int32 size = FMath::Clamp(config->minimapTextureSize, 16, 512);
    if(mapTexture == nullptr || textureSize != size){
        mapTexture = UTexture2D::CreateTransient(size, size, PF_B8G8R8A8);
        if(mapTexture == nullptr){
            return;
        }
        mapTexture->Filter = TF_Bilinear;
        mapTexture->AddressX = TA_Clamp;
        mapTexture->AddressY = TA_Clamp;
        mapTexture->SRGB = true;
        mapTexture->NeverStream = true;
        mapTexture->UpdateResource();
        textureSize = size;
        if(mapImage != nullptr){
            mapImage->SetBrushResourceObject(mapTexture);
        }
    }

    // Row 0 is north, column 0 is west (before the north yaw: the grid is read in world axes, see the guide).
    TArray<FGameplayTag> tags;
    const UWaterRegistrySubsystem* water = UWaterRegistrySubsystem::get(ownerWidget);
    if(water != nullptr){
        water->sampleGroundTypes(center, config->minimapRangeMeters * 100.0f, size, config->minimapNorthYawDegrees, tags);
    }

    TArray<FColor> pixels;
    pixels.SetNumUninitialized(size * size);
    const float radius = size * 0.5f;
    for(int32 row = 0; row < size; row++){
        for(int32 column = 0; column < size; column++){
            const float dx = (column + 0.5f) - radius;
            const float dy = (row + 0.5f) - radius;
            FColor color = FColor(0, 0, 0, 0);
            if(dx * dx + dy * dy <= radius * radius){
                const int32 index = row * size + column;
                color = tags.IsValidIndex(index) ? fallbackGroundColor(tags[index], config) : config->minimapDefaultGroundColor;
                color.A = 255;
            }
            pixels[row * size + column] = color;
        }
    }

    FTexture2DMipMap& mip = mapTexture->GetPlatformData()->Mips[0];
    void* data = mip.BulkData.Lock(LOCK_READ_WRITE);
    FMemory::Memcpy(data, pixels.GetData(), pixels.Num() * sizeof(FColor));
    mip.BulkData.Unlock();
    mapTexture->UpdateResource();
}

void UHUDMinimapController::updateFriends(const FVector& playerLocation, const UDA_UIConfig* config){
    UWorld* world = (ownerWidget != nullptr) ? ownerWidget->GetWorld() : nullptr;
    APlayerController* controller = (ownerWidget != nullptr) ? ownerWidget->GetOwningPlayer() : nullptr;
    AGameStateBase* gameState = (world != nullptr) ? world->GetGameState() : nullptr;
    if(friendsCanvas == nullptr || controller == nullptr || gameState == nullptr){
        return;
    }

    const float laidOutWidth = friendsCanvas->GetCachedGeometry().GetLocalSize().X;
    const float canvasSize = (laidOutWidth > 1.0f) ? laidOutWidth : config->minimapCanvasFallbackSize;
    const float unit = canvasSize / FMath::Max(1.0f, config->minimapCanvasFallbackSize);
    const float rangeCm = config->minimapRangeMeters * 100.0f;

    TSet<int32> seen;
    for(APlayerState* playerState : gameState->PlayerArray){
        if(playerState == nullptr || playerState == controller->PlayerState){
            continue;
        }
        // Where the friend is: the replicated map position first (it exists for a far friend too), the pawn when that is not there yet.
        FVector friendLocation = FVector::ZeroVector;
        bool known = false;
        const UPlayerMapPositionComponent* mapPosition = playerState->FindComponentByClass<UPlayerMapPositionComponent>();
        if(mapPosition != nullptr && mapPosition->hasLocation()){
            friendLocation = mapPosition->getLocation();
            known = true;
        }
        if(const APawn* friendPawn = playerState->GetPawn()){
            friendLocation = friendPawn->GetActorLocation();
            known = true;
        }
        if(!known){
            continue;
        }

        const int32 playerId = playerState->GetPlayerId();
        seen.Add(playerId);
        TObjectPtr<UImage>* found = friendMarkers.Find(playerId);
        UImage* marker = (found != nullptr) ? found->Get() : nullptr;
        if(marker == nullptr){
            marker = NewObject<UImage>(ownerWidget);
            marker->SetColorAndOpacity(FLinearColor::FromSRGBColor(config->minimapMarkerColor));
            marker->SetVisibility(ESlateVisibility::HitTestInvisible);
            if(!config->minimapFriendTexture.IsNull()){
                marker->SetBrushFromSoftTexture(config->minimapFriendTexture);
            }
            friendsCanvas->AddChild(marker);
            friendMarkers.Add(playerId, marker);
        }

        const FVector delta = friendLocation - playerLocation;
        bool pinned = false;
        bool outOfRange = false;
        const FVector2D position = computeMarkerPosition(FVector2D(delta.X, delta.Y), config->minimapNorthYawDegrees, rangeCm, canvasSize, config->minimapRimFraction, pinned, outOfRange);
        const float markerSize = (outOfRange ? config->minimapFriendFarSize : config->minimapFriendSize) * unit;
        if(UCanvasPanelSlot* slot = Cast<UCanvasPanelSlot>(marker->Slot)){
            slot->SetAutoSize(false);
            slot->SetAlignment(FVector2D(0.5, 0.5));
            slot->SetSize(FVector2D(markerSize, markerSize));
            slot->SetPosition(position);
        }
    }

    // A friend who left, or whose position is not known any more, loses his ring.
    TArray<int32> toRemove;
    for(const TPair<int32, TObjectPtr<UImage>>& pair : friendMarkers){
        if(!seen.Contains(pair.Key)){
            toRemove.Add(pair.Key);
        }
    }
    for(const int32 playerId : toRemove){
        if(UImage* marker = friendMarkers[playerId]){
            marker->RemoveFromParent();
        }
        friendMarkers.Remove(playerId);
    }
}
