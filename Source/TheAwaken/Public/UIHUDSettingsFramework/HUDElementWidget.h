#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "GameplayTagContainer.h"
#include "HUDElementWidget.generated.h"

// The base declares events only; the designer's UMG draws the bar, the icon or the ring.
// One Blueprint child per element: WBP_HUD_Health, _Stamina, _Hunger, _Thirst, _ExternalArmor,
// _InteractionPrompt, _ChatBox, _BuildFeedback.
UCLASS(Abstract, BlueprintType, Blueprintable)
class THEAWAKEN_API UHUDElementWidget : public UCommonUserWidget{
    GENERATED_BODY()

public:
    UPROPERTY(BlueprintReadOnly, Category="HUD")
    FGameplayTag elementTag;

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onNumbersChanged(float current, float maximum);

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onTierChanged(int32 tier);

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onArmorChanged(bool equipped, float wearFraction);

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onPromptChanged(const FText& verbText, const FText& objectName, const FText& keyText, bool isHold);

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onPromptCleared();

    // The hold ring is time-based (a start time and a duration), not a per-frame value (Doc02 8).
    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onHoldStarted(float durationSeconds);

    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onHoldCancelled(const FText& reasonText);

    // The warning state of the element changed. Only color and opacity change in it (Step 7.7, D-74).
    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onWarningChanged(bool warning);

    // The sender and the text are shown as received (one of the two allowed exceptions to "every text is a key").
    UFUNCTION(BlueprintImplementableEvent, Category="HUD")
    void onChatLine(const FString& senderName, const FString& messageText);
};
