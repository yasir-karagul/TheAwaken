#pragma once
#include "UObject/Interface.h"
#include "TimeFramework/00Enums/E_TimeFramework.h"
#include "BPI_SleepEligibility.generated.h"

UINTERFACE(MinimalAPI, Blueprintable)
class UBPI_SleepEligibility : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_SleepEligibility{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    E_SleepCountState getSleepCountState();

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    bool canRegisterToSleep();

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    bool hasAwareHostileNearby();

    // Doc B12 guide problem 12 (PROPOSED edit to R12): measured from the sleep object, as B12 3.22 says (A106, XQ-S3-14).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    bool hasAwareHostileNear(FVector location);
};
