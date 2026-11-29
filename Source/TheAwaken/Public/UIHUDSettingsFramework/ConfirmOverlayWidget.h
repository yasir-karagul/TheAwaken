#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "UIHUDSettingsFramework/ScreenBaseWidget.h"
#include "UIHUDSettingsFramework/01Structs/S_UIHUDSettingsFramework.h"
#include "ConfirmOverlayWidget.generated.h"

// The generic confirm dialog (Step 13.7): one text, up to three buttons, a timeout owned by the dialog and a
// default button that answers when the time runs out. It knows nothing about what a button means.
// Registered as UI.Screen.Confirm on the Overlay layer with takesInput = true.
UCLASS(Abstract)
class THEAWAKEN_API UConfirmOverlayWidget : public UScreenBaseWidget{
    GENERATED_BODY()

public:
    // The Blueprint child shows the text, builds one button per entry and focuses the safe button.
    UFUNCTION(BlueprintImplementableEvent, Category="Confirm")
    void onConfigured(const FText& message, const TArray<FText>& buttonTexts, int32 safeButtonIndex);

    // Called each second while a timeout runs; remainingSeconds counts down to 0.
    UFUNCTION(BlueprintImplementableEvent, Category="Confirm")
    void onCountdown(int32 remainingSeconds);

    // The Blueprint button calls this with its index.
    UFUNCTION(BlueprintCallable, Category="Confirm")
    void pressButton(int32 buttonIndex);

protected:
    virtual void NativeOnActivated() override;
    virtual void NativeOnDeactivated() override;

private:
    bool tickSecond(float deltaTime);
    void stopCountdown();
    void answer(int32 buttonIndex, bool timedOut);

    FS_UIShowConfirmMessage current;
    int32 secondsLeft = 0;
    bool answered = false;
    // Core ticker, not a world timer: the world is paused while the pause menu is open in single player.
    FTSTicker::FDelegateHandle countdownHandle;
};
