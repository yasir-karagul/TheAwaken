#pragma once
#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_LoadingLayerHost.generated.h"

class ULoadingCoverWidget;
class ULoadingFailureWidget;

UINTERFACE(MinimalAPI, BlueprintType)
class UBPI_LoadingLayerHost : public UInterface{
    GENERATED_BODY()
};

/** Implemented by the B17 local UI manager. B17 owns the layer container; this interface lets B16 put its two widgets (cover and failure dialogue) on the Loading layer, the top-most Common UI stack. */
class THEAWAKEN_API IBPI_LoadingLayerHost{
    GENERATED_BODY()

public:
    /** Creates the cover on the Loading layer and returns it. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    ULoadingCoverWidget* pushLoadingCover(TSubclassOf<ULoadingCoverWidget> coverClass);

    /** Removes the cover. The widget may already be gone after a map change, so the host must accept an invalid pointer. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    void popLoadingCover(ULoadingCoverWidget* cover);

    /** Creates the failure dialogue on the Loading layer, above the cover, and returns it. Its buttons call ULoadingScreenSubsystem::chooseFailureAction. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    ULoadingFailureWidget* pushLoadingFailure(TSubclassOf<ULoadingFailureWidget> failureClass);

    /** Removes the dialogue. Accept an invalid pointer, as for the cover. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    void popLoadingFailure(ULoadingFailureWidget* failure);
};
