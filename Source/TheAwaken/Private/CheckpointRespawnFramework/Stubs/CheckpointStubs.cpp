#include "CheckpointRespawnFramework/Stubs/CheckpointStubs.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"

bool UStubCheckpointGuardService::isZoneClear_Implementation(FName zoneId){
    return !zonesNotClear.Contains(zoneId);
}

int32 UStubCheckpointGuardService::requestGuards_Implementation(FGuid checkpointId, FName zoneId, APlayerState* player, int32 count, FVector aroundLocation){
    requestCount++;
    lastRequestedCount = count;
    CHECKPOINT_LOG(Log, this, "Stub guards: %d requested for zone %s, none spawned (Doc R14 not built)", count, *zoneId.ToString());
    return 0;
}

bool UStubAwayDeathResolver::detachHeldBag_Implementation(const FString& playerIdentity, FVector location){
    detachRequests++;
    return false;   // no held inventory without B20: the bag is detached on the return instead
}

void UStubAwayDeathResolver::storeAwayOutcome_Implementation(const FS_PendingAwayDeath& outcome){
    outcomes.Add(outcome);
    CHECKPOINT_LOG(Log, this, "Stub away outcome for %s: %s", *outcome.playerIdentity, outcome.wasRevived ? TEXT("revived") : TEXT("bled out"));
}
