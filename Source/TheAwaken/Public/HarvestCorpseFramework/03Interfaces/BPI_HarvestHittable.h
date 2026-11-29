#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "BPI_HarvestHittable.generated.h"

UINTERFACE(BlueprintType)
class UBPI_HarvestHittable : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_HarvestHittable{
    GENERATED_BODY()

public:
    // Server. A melee hit landed on this object (Doc R03 3.3, the object branch). Return true when the object took the hit, so
    // Combat stops looking for another receiver. The weapon is damageEvent.weaponItemId (HD17).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Awaken|Harvest")
    bool receiveHarvestHit(const FS_DamageEvent& damageEvent);
};
