#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Volume.h"
#include "BagBlockVolume.generated.h"

// Level content, not saved, never replicated, holds no state (B17 3.6, PROPOSED name):
// the bag cannot be opened inside this box.
UCLASS()
class THEAWAKEN_API ABagBlockVolume : public AVolume{
    GENERATED_BODY()
};
