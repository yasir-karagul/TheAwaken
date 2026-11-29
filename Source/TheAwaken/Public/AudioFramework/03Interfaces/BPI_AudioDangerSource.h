#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "AudioFramework/00Enums/E_AudioFramework.h"
#include "BPI_AudioDangerSource.generated.h"

// Implemented by an enemy character (C++ or Blueprint) so the danger estimate can read it (Doc R09 3.8, Step 11).
// Audio knows nothing else about the enemy: no health, no AI state. Doc B12 3.11a replicates the two values.
UINTERFACE(BlueprintType)
class THEAWAKEN_API UBPI_AudioDangerSource : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_AudioDangerSource{
    GENERATED_BODY()

public:
    // Idle, Aware or Fighting right now.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    E_AudioDangerLevel getDangerLevel() const;

    // How much this enemy adds to the estimate. A wolf is 1, a boss more. 0 or less means "use 1".
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable)
    float getDangerWeight() const;
};
