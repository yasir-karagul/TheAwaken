#pragma once

#include "CoreMinimal.h"

// R07 Step 2: the cross-asset data check (Doc02 19.8). The per-asset checks are each asset's IsDataValid.
struct THEAWAKEN_API FCharacterAnimationValidation{
    // Fails on: an empty settings reference; an E_WeaponType (not None) with no DA_WeaponAnimSet; a Locomotion.ClimbKind leaf with no
    // DA_ClimbKind or two assets sharing a kindTag; any asset whose own IsDataValid fails. Returns the number of errors.
    static int32 validateAll(TArray<FString>& outErrors);
};
