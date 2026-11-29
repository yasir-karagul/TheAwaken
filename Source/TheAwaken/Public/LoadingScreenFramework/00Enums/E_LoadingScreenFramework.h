#pragma once
#include "CoreMinimal.h"
#include "E_LoadingScreenFramework.generated.h"

/** The cover's life. Hidden means no cover; Failed means the cover is up and the failure dialogue is showing. */
UENUM(BlueprintType)
enum class E_LoadingPhase : uint8{
    Hidden,
    Showing,
    Lifting,
    Failed
};

/** The two buttons of the failure dialogue (B16 3.6). */
UENUM(BlueprintType)
enum class E_LoadingFailChoice : uint8{
    TryAgain,
    ReturnToMainMenu
};
