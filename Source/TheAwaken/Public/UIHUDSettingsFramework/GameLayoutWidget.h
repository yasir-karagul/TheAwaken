#pragma once

#include "CoreMinimal.h"
#include "CommonUserWidget.h"
#include "UIHUDSettingsFramework/00Enums/E_UIHUDSettingsFramework.h"
#include "GameLayoutWidget.generated.h"

class UCommonActivatableWidget;
class UCommonActivatableWidgetStack;
class UOverlay;

// Five layers (B17 3.2). Loading, Menu and Screen are Common UI stacks (a stack shows only its top).
// HUD and Overlay are free layers (a plain Overlay that can hold several children), D-4.
// Blueprint child WBP_GameLayout: widget names must be exactly loadingStack, menuStack, screenStack
// (Common Activatable Widget Stack) and hudLayer, overlayLayer (Overlay). Draw order, bottom to top:
// menuStack, hudLayer, screenStack, overlayLayer, loadingStack.
UCLASS(Abstract, BlueprintType, Blueprintable)
class THEAWAKEN_API UGameLayoutWidget : public UCommonUserWidget{
    GENERATED_BODY()

public:
    UCommonActivatableWidget* pushToLayer(E_UILayer layer, TSubclassOf<UCommonActivatableWidget> widgetClass);
    void removeFromLayer(E_UILayer layer, UCommonActivatableWidget* widget);
    UCommonActivatableWidget* getTopOfLayer(E_UILayer layer) const;
    UCommonActivatableWidgetStack* getStack(E_UILayer layer) const;

protected:
    UPROPERTY(BlueprintReadOnly, meta=(BindWidget))
    TObjectPtr<UCommonActivatableWidgetStack> loadingStack;

    UPROPERTY(BlueprintReadOnly, meta=(BindWidget))
    TObjectPtr<UCommonActivatableWidgetStack> menuStack;

    UPROPERTY(BlueprintReadOnly, meta=(BindWidget))
    TObjectPtr<UCommonActivatableWidgetStack> screenStack;

    UPROPERTY(BlueprintReadOnly, meta=(BindWidget))
    TObjectPtr<UOverlay> hudLayer;

    UPROPERTY(BlueprintReadOnly, meta=(BindWidget))
    TObjectPtr<UOverlay> overlayLayer;
};
