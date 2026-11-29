#pragma once

#include "CoreMinimal.h"
#include "E_VFXFramework.generated.h"

UENUM(BlueprintType)
enum class E_EffectLifetimeMode : uint8{
    Temporary UMETA(DisplayName="Temporary"),
    Persistent UMETA(DisplayName="Persistent")
};
