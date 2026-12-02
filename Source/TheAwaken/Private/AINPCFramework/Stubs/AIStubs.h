// Private/AINPCFramework/Stubs/AIStubs.h
// Doc R14's USpawnSubsystem replaces this when its world begins play (it registers itself as the population seam). The stub stays for
// builds and worlds without R14 (a bare spec world). Logs every call and creates nothing (requestGuards returns 0, which B02 handles: S2-F25).
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "AINPCFramework/03Interfaces/BPI_AIPopulationService.h"
#include "AIStubs.generated.h"

UCLASS()
class UStubAIPopulationService : public UObject, public IBPI_AIPopulationService{
    GENERATED_BODY()

public:
    virtual int32 requestGuards_Implementation(FGuid checkpointId, FName zoneId, APlayerState* player, int32 count, FVector aroundLocation) override;
    virtual void recreateResidents_Implementation(FName zoneId, const TMap<FGuid, int32>& residentGuardPoints) override;
    virtual void recordNpcDeath_Implementation(FGuid npcId) override;

    // Tests read what B12 asked.
    int32 guardRequests = 0;
    int32 recreateCalls = 0;
    TArray<FGuid> reportedDeaths;
};
