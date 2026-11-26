// Difficulty Framework (Doc B13): log category (Doc B22 3.10).
// One Log-level line for each state change: profiles loaded, applyChosenDifficulty,
// applyLoadedDifficulty, switch accepted, switch refused, client carrier first sync,
// client carrier change.
#pragma once

#include "CoreMinimal.h"

DECLARE_LOG_CATEGORY_EXTERN(LogAwakenDifficulty, Log, All);
