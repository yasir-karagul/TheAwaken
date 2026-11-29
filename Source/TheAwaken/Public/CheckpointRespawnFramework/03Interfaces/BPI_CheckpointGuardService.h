#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_CheckpointGuardService.generated.h"

class APlayerState;

UINTERFACE(BlueprintType)
class UBPI_CheckpointGuardService : public UInterface{
    GENERATED_BODY()
};

// CD17: Docs B12 (zone records, 3.19/3.23) and R14 (RequestGuards, 3.3) answer this. Registered in R01's seam registry.
class THEAWAKEN_API IBPI_CheckpointGuardService{
    GENERATED_BODY()

public:
    // Query. Is this enemy zone currently clear? Read from the zone record, never from a loaded actor (3.6).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable) bool isZoneClear(FName zoneId);
    // Command, host. Doc R14 RequestGuards(Checkpoint, Player): `count` guards of the zone's own types, a few metres from the
    // player, in sight. Returns how many really spawned (0 is valid: the player respawns without guards, S2-F25).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable) int32 requestGuards(FGuid checkpointId, FName zoneId, APlayerState* player, int32 count, FVector aroundLocation);
};
