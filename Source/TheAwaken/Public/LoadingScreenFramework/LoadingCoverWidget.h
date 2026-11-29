#pragma once
#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "LoadingScreenFramework/01Structs/S_LoadingScreenFramework.h"
#include "LoadingCoverWidget.generated.h"

/** C++ base of W_LoadingScreen. The Blueprint child draws; the subsystem only sends it these three events.
 *  The looping symbol is part of the Blueprint child and runs by itself from Construct. Nothing here drives it: there is no progress value. */
UCLASS(Abstract)
class THEAWAKEN_API ULoadingCoverWidget : public UCommonActivatableWidget{
    GENERATED_BODY()

public:
    ULoadingCoverWidget(const FObjectInitializer& objectInitializer);

    /** The Loading input mode. B17 3.3 says this mode is set by its owner, B16, and wins over the screen stack: game input blocked, cursor hidden. The pause key is not read because no game mapping context is active in this mode. */
    virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;   // *Verify* the return type against 5.8

    UFUNCTION(BlueprintImplementableEvent, Category = "Loading")
    void showScreen(const FS_LoadingPresentation& presentation);

    UFUNCTION(BlueprintImplementableEvent, Category = "Loading")
    void showNotice(const FText& notice);

    /** Play the fade out over this many seconds. The subsystem removes the widget when the time is up. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Loading")
    void beginLift(float fadeSeconds);
};
