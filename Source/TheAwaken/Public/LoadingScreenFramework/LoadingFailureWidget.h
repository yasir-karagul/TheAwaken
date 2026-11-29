#pragma once
#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "LoadingFailureWidget.generated.h"

/** C++ base of W_LoadingFailure (B16 3.6). It sits on the same Loading layer as the cover, above it. */
UCLASS(Abstract)
class THEAWAKEN_API ULoadingFailureWidget : public UCommonActivatableWidget{
    GENERATED_BODY()

public:
    ULoadingFailureWidget(const FObjectInitializer& objectInitializer);

    /** The dialogue has buttons, so it takes the cursor (B17 3.3, overlay with buttons). */
    virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;   // *Verify* the return type against 5.8

    /** The message and both button labels arrive as finished text, never as keys. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Loading")
    void showFailure(const FText& message, const FText& tryAgainLabel, const FText& returnToMenuLabel);

    UFUNCTION(BlueprintCallable, Category = "Loading")
    void pressTryAgain();

    UFUNCTION(BlueprintCallable, Category = "Loading")
    void pressReturnToMenu();
};
