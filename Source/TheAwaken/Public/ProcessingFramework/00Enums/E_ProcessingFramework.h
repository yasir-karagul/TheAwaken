#pragma once

#include "CoreMinimal.h"
#include "E_ProcessingFramework.generated.h"

// PD9: where an inserted item comes from. A station state is a tag (Processing.State.*), not an enum (spec §5).
UENUM(BlueprintType)
enum class E_ProcessingInputSource : uint8{
    Hands,   // a carried heavy item (Doc B07): a log for the sawmill
    Bag      // a stack or an instance in the bag (Doc R01)
};
