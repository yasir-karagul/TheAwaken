#include "UIHUDSettingsFramework/GameLayoutWidget.h"
#include "CommonActivatableWidget.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "UIHUDSettingsFramework/AwakenUILog.h"

UCommonActivatableWidgetStack* UGameLayoutWidget::getStack(E_UILayer layer) const{
    if(layer == E_UILayer::Loading){
        return loadingStack;
    }
    if(layer == E_UILayer::Menu){
        return menuStack;
    }
    if(layer == E_UILayer::Screen){
        return screenStack;
    }
    return nullptr;
}

UCommonActivatableWidget* UGameLayoutWidget::pushToLayer(E_UILayer layer, TSubclassOf<UCommonActivatableWidget> widgetClass){
    if(widgetClass == nullptr){
        UE_LOG(LogAwakenUI, Warning, TEXT("[%s] pushToLayer called with an empty widget class"), *getUIRoleName(GetWorld()));
        return nullptr;
    }

    UCommonActivatableWidgetStack* stack = getStack(layer);
    if(stack != nullptr){
        return stack->AddWidget(widgetClass);
    }

    UOverlay* freeLayer = nullptr;
    if(layer == E_UILayer::Hud){
        freeLayer = hudLayer;
    }else if(layer == E_UILayer::Overlay){
        freeLayer = overlayLayer;
    }
    if(freeLayer == nullptr){
        return nullptr;
    }

    UCommonActivatableWidget* widget = CreateWidget<UCommonActivatableWidget>(GetOwningPlayer(), widgetClass);
    if(widget == nullptr){
        return nullptr;
    }

    // Every child of a free layer fills the whole screen.
    UOverlaySlot* overlaySlot = Cast<UOverlaySlot>(freeLayer->AddChild(widget));
    if(overlaySlot != nullptr){
        overlaySlot->SetHorizontalAlignment(HAlign_Fill);
        overlaySlot->SetVerticalAlignment(VAlign_Fill);
    }
    widget->ActivateWidget();
    return widget;
}

void UGameLayoutWidget::removeFromLayer(E_UILayer layer, UCommonActivatableWidget* widget){
    if(widget == nullptr){
        return;
    }

    UCommonActivatableWidgetStack* stack = getStack(layer);
    if(stack != nullptr){
        stack->RemoveWidget(*widget);
        return;
    }

    widget->DeactivateWidget();
    widget->RemoveFromParent();
}

UCommonActivatableWidget* UGameLayoutWidget::getTopOfLayer(E_UILayer layer) const{
    UCommonActivatableWidgetStack* stack = getStack(layer);
    if(stack != nullptr){
        return stack->GetActiveWidget();
    }
    return nullptr;
}
