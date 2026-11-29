#pragma once
#include "CoreMinimal.h"
#include "E_GameFlowSaveSlotFramework.generated.h"

// Doc B06 5. Drives which CommonUI layer the widgets show. B06 only holds the state; the widgets push and pop the layers (decision D5).
UENUM(BlueprintType)
enum class E_GameFlowState : uint8{
    MainMenu,
    Loading,
    InGame
};

// Which rung of the safe-position ladder a player's spot came from (Doc R13 3.11). Used for the log line and the tests.
UENUM(BlueprintType)
enum class E_GameFlowSpotRung : uint8{
    Saved,
    NearestSavePoint,
    GameStart,
    GameStartNearby,
    Unusable
};
