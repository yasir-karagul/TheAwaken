#pragma once

#include "CoreMinimal.h"
#include "E_CheckpointRespawnFramework.generated.h"

// B02 §5. Owned by Doc B02 (CD1). Small, closed, ordinal. Never saved (§12).
UENUM(BlueprintType)
enum class E_PlayerLifeState : uint8{
    Healthy,
    Downed,       // co-op only (3.5)
    Restrained,   // after an Enemy-checkpoint respawn (4.5)
    Arriving,     // the short wait after a respawn teleport (3.6, S2-F09)
    Dead          // between the confirmed death and the respawn
};

// B02 §5. A static property of each checkpoint, and the result of ClassifyDeath.
UENUM(BlueprintType)
enum class E_CheckpointType : uint8{
    Enemy,
    Friendly
};

// Guide addition (CD10): which rung of the arrival ladder the player ended on.
UENUM(BlueprintType)
enum class E_ArrivalRung : uint8{
    Checkpoint,
    SavePoint,
    GameStart,
    Released      // no rung became ready: released free, immune for a moment, error logged (3.6)
};
