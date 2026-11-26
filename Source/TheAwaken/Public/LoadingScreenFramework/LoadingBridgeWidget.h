#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LoadingScreenFramework/01Structs/S_LoadingScreenFramework.h"
#include "LoadingBridgeWidget.generated.h"

/** C++ base of W_LoadingScreenBridge, the widget the engine shows while the map switches (B16 3.7). It is a plain UUserWidget, not an activatable one:
 *  it lives outside every Common UI layer and has no local player. Keep it light: no bindings, no world access, and no UMG animation tracks,
 *  because the game thread is blocked while the map loads and a UMG animation freezes. The looping symbol is a Circular Throbber widget,
 *  which animates in Slate and not in UMG (step 9 and step 10). */
UCLASS(Abstract)
class THEAWAKEN_API ULoadingBridgeWidget : public UUserWidget{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintImplementableEvent, Category = "Loading")
    void showScreen(const FS_LoadingPresentation& presentation);
};
