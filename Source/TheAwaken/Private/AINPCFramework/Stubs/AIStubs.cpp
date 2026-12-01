// Private/AINPCFramework/Stubs/AIStubs.cpp
#include "AINPCFramework/Stubs/AIStubs.h"
#include "AINPCFramework/AINPCLog.h"

int32 UStubAIPopulationService::requestGuards_Implementation(FGuid checkpointId, FName zoneId, APlayerState* player, int32 count, FVector aroundLocation){
    guardRequests++;
    AI_LOG(Log, this, "PLACEHOLDER population (R14 not built): requestGuards zone %s, %d guard(s) asked, 0 spawned", *zoneId.ToString(), count);
    return 0;
}

void UStubAIPopulationService::recreateResidents_Implementation(FName zoneId, const TMap<FGuid, int32>& residentGuardPoints){
    recreateCalls++;
    AI_LOG(Log, this, "PLACEHOLDER population (R14 not built): recreateResidents zone %s, %d id(s), none created", *zoneId.ToString(), residentGuardPoints.Num());
}

void UStubAIPopulationService::recordNpcDeath_Implementation(FGuid npcId){
    reportedDeaths.Add(npcId);
    AI_LOG(Log, this, "PLACEHOLDER population (R14 not built): friendly NPC %s died, no respawn scheduled", *npcId.ToString());
}
