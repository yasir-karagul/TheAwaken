#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "CommonInputModeTypes.h"
#include "GameplayTagContainer.h"
#include "Input/UIActionBindingHandle.h"
#include "UIHUDSettingsFramework/00Enums/E_UIHUDSettingsFramework.h"
#include "ScreenBaseWidget.generated.h"

class UInputAction;

// The base of every screen (Phases 10 to 12). It carries its own tag, gives Common UI its input
// config, and closes on Back (and, optionally, on the same action that opens it).
UCLASS(Abstract, BlueprintType, Blueprintable)
class THEAWAKEN_API UScreenBaseWidget : public UCommonActivatableWidget{
    GENERATED_BODY()

public:
    UScreenBaseWidget(const FObjectInitializer& objectInitializer);

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Screen")
    FGameplayTag screenTag;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Screen")
    E_UIInputMode inputMode = E_UIInputMode::Screen;

    // Screens that must not close with Back (the death screen) set this to false.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Screen")
    bool backCloses = true;

    // The same Enhanced Input action as the open key: pressing it again closes the screen.
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Screen")
    TObjectPtr<UInputAction> closeAction;

    UFUNCTION(BlueprintCallable, Category="Screen")
    void requestClose();

    virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

protected:
    virtual bool NativeOnHandleBackAction() override;
    virtual void NativeOnActivated() override;
    virtual void NativeOnDeactivated() override;

private:
    FUIActionBindingHandle closeBindingHandle;
};
