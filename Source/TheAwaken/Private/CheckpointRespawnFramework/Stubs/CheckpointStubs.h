#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CheckpointRespawnFramework/03Interfaces/BPI_AwayDeathResolver.h"
#include "CheckpointRespawnFramework/03Interfaces/BPI_CheckpointGuardService.h"
#include "CheckpointStubs.generated.h"

// STUB — replaced by UAIServices when Doc B12 is initialized (zones; guards forwarded to Doc R14). Every zone is clear; no guard ever spawns;
// requests are recorded. Kept for B02's own tests.
UCLASS()
class UStubCheckpointGuardService : public UObject, public IBPI_CheckpointGuardService{
    GENERATED_BODY()

public:
    UPROPERTY() TSet<FName> zonesNotClear;
    UPROPERTY() int32 requestCount = 0;
    UPROPERTY() int32 lastRequestedCount = 0;

    virtual bool isZoneClear_Implementation(FName zoneId) override;
    virtual int32 requestGuards_Implementation(FGuid checkpointId, FName zoneId, APlayerState* player, int32 count, FVector aroundLocation) override;
};

// TEMPORARY STUB — owner: Doc B20. Records the outcomes of kept pawns.
UCLASS()
class UStubAwayDeathResolver : public UObject, public IBPI_AwayDeathResolver{
    GENERATED_BODY()

public:
    UPROPERTY() TArray<FS_PendingAwayDeath> outcomes;
    UPROPERTY() int32 detachRequests = 0;

    virtual void storeAwayOutcome_Implementation(const FS_PendingAwayDeath& outcome) override;
    virtual bool detachHeldBag_Implementation(const FString& playerIdentity, FVector location) override;
};
