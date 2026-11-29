#include "UIHUDSettingsFramework/ConfirmOverlayWidget.h"
#include "UIHUDSettingsFramework/LocalUIManager.h"
#include "UIHUDSettingsFramework/AwakenUILog.h"
#include "UIHUDSettingsFramework/02Tags/T_UIHUDSettingsFramework.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"

// The guide's file included T_SettingsFramework.h but used T_UI_Confirm_Answered, which is declared in
// T_UIFramework.h; this file includes the right header.

void UConfirmOverlayWidget::NativeOnActivated(){
    Super::NativeOnActivated();

    ULocalPlayer* localPlayer = GetOwningLocalPlayer();
    ULocalUIManager* manager = (localPlayer != nullptr) ? localPlayer->GetSubsystem<ULocalUIManager>() : nullptr;
    if(manager == nullptr || !manager->takeNextConfirm(current)){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] Confirm overlay opened with no waiting request: closing"), *getUIRoleName(GetWorld()));
        requestClose();
        return;
    }

    answered = false;
    TArray<FText> texts;
    for(int32 index = 0; index < current.buttonKeys.Num(); index++){
        texts.Add(manager->resolveText(current.buttonKeys[index]));
    }
    onConfigured(manager->resolveText(current.messageKey), texts, current.defaultButtonIndex);

    if(current.timeoutSeconds > 0.0f){
        secondsLeft = FMath::CeilToInt(current.timeoutSeconds);
        onCountdown(secondsLeft);
        // GUIDE DEVIATION: the guide uses the game instance's timer manager. World timers do not run while the
        // world is paused, and this dialog opens from Options, which opens from the pause menu, which pauses the
        // world in single player; the timeout of a Keep or Discard change would never fire. The core ticker
        // is a one-second real-time timer, not a per-frame Tick.
        stopCountdown();
        countdownHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UConfirmOverlayWidget::tickSecond), 1.0f);
    }
}

void UConfirmOverlayWidget::stopCountdown(){
    if(countdownHandle.IsValid()){
        FTSTicker::GetCoreTicker().RemoveTicker(countdownHandle);
        countdownHandle.Reset();
    }
}

void UConfirmOverlayWidget::NativeOnDeactivated(){
    stopCountdown();
    // A close with no answer (a scene start, a loading cover, closing Options) raises nothing: the caller
    // treats a close with no answer as Discard (Step 13.7).
    Super::NativeOnDeactivated();
}

bool UConfirmOverlayWidget::tickSecond(float deltaTime){
    secondsLeft--;
    onCountdown(FMath::Max(secondsLeft, 0));
    if(secondsLeft <= 0){
        countdownHandle.Reset();                    // this ticker element ends by returning false
        answer(current.defaultButtonIndex, true);   // behaves as the default button
        return false;
    }
    return true;
}

void UConfirmOverlayWidget::pressButton(int32 buttonIndex){
    answer(buttonIndex, false);
}

void UConfirmOverlayWidget::answer(int32 buttonIndex, bool timedOut){
    if(answered){
        return;
    }
    answered = true;

    stopCountdown();

    UGameInstance* gameInstance = getUIGameInstance(this);
    if(gameInstance != nullptr){
        UGameplayMessageSubsystem* router = gameInstance->GetSubsystem<UGameplayMessageSubsystem>();
        if(router != nullptr){
            FS_UIConfirmAnsweredMessage message;
            message.requestId = current.requestId;
            message.buttonIndex = buttonIndex;
            message.timedOut = timedOut;
            router->BroadcastMessage(T_UI_Confirm_Answered, message);
        }
    }
    requestClose();
}
