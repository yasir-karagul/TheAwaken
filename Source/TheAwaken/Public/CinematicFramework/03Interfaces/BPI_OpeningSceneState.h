#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_OpeningSceneState.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UBPI_OpeningSceneState : public UInterface{
    GENERATED_BODY()
};

// Implemented by AAwakenPlayerState (Step 9). Doc R17 section 6 and Doc R13 3.10: a missing flag reads as false, so the scene plays.
class THEAWAKEN_API IBPI_OpeningSceneState{
    GENERATED_BODY()
public:
    // Query
    UFUNCTION(BlueprintNativeEvent, Category = "Cinematic")
    bool getOpeningSceneDone() const;

    // Command. Host only.
    UFUNCTION(BlueprintNativeEvent, Category = "Cinematic")
    void setOpeningSceneDone(bool done);
};
