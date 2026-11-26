#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Volume.h"
#include "BagAllowVolume.generated.h"

// Level content, not saved, never replicated, holds no state (B17 3.6, PROPOSED name):
// the bag can be opened inside this box even where an automatic block would refuse it.
UCLASS()
class THEAWAKEN_API ABagAllowVolume : public AVolume{
    GENERATED_BODY()
};
