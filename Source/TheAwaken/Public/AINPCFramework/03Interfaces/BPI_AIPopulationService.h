// Public/AINPCFramework/03Interfaces/BPI_AIPopulationService.h
// OUTGOING (guide Steps 21, 23). Doc R14 Spawn answers it and registers itself in R01's seam registry. Until R14 is built,
// UStubAIPopulationService (TEMPORARY, owner R14) logs every call and creates nothing.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "BPI_AIPopulationService.generated.h"

class APlayerState;

UINTERFACE(BlueprintType)
class UBPI_AIPopulationService : public UInterface{
    GENERATED_BODY()
};

class THEAWAKEN_API IBPI_AIPopulationService{
    GENERATED_BODY()

public:
    // Command, host. R14 RequestGuards(Checkpoint, Player): `count` guards of the zone's own types near the player. Returns how many R14
    // accepted (0 is valid: the player respawns without guards, S2-F25). R14 adds them to the zone as pending residents before any actor exists.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable) int32 requestGuards(FGuid checkpointId, FName zoneId, APlayerState* player, int32 count, FVector aroundLocation);
    // Command, host. A post-restore hint only (S5-F05, S5-F06): R14 re-creates its own residents from its manifest at GameFlow.WorldRestored.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable) void recreateResidents(FName zoneId, const TMap<FGuid, int32>& residentGuardPoints);
    // Command, host. A friendly NPC died (3.21). R14 owns the respawn schedule and the found place.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable) void recordNpcDeath(FGuid npcId);
};
