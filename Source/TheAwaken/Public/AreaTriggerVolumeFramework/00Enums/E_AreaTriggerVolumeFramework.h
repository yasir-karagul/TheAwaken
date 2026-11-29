#pragma once

#include "CoreMinimal.h"
#include "E_AreaTriggerVolumeFramework.generated.h"

// Doc B15 3.1. Story advances a story part and only the host counts. Discovery unlocks a blueprint, an NPC or a location and any player counts.
UENUM(BlueprintType)
enum class E_TriggerKind : uint8{
    Story,
    Discovery
};
