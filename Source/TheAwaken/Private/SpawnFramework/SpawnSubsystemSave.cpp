// Private/SpawnFramework/SpawnSubsystemSave.cpp
// Doc R14 §9, guide Step 17. Key Spawn, World scope, version 1, restored at row 5b. restoreFromSnapshot only replaces the records:
// every actor is created at GameFlow.WorldRestored.
#include "SpawnFramework/SpawnSubsystem.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "SpawnFramework/SpawnLog.h"

FName USpawnSubsystem::getSaveKey_Implementation() const{
    return TEXT("Spawn");   // never rename after release (Doc02 19.3)
}

E_SaveScope USpawnSubsystem::getSaveScope_Implementation() const{
    return E_SaveScope::World;
}

int32 USpawnSubsystem::getSnapshotVersion_Implementation() const{
    return 1;
}

APlayerState* USpawnSubsystem::getSaveOwner_Implementation() const{
    return nullptr;
}

bool USpawnSubsystem::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    FS_SpawnSaveRecord data;
    data.regarrisonTimers = regarrisonTimers;
    data.respawnRecords = respawnRecords;
    data.foundPlaces = foundPlaces;
    manifest.GenerateValueArray(data.residents);
    for(const TPair<FGuid, FS_SpawnedFriendly>& pair : friendlyManifest){
        FS_SpawnedFriendly friendly = pair.Value;
        if(const AActor* actor = pair.Value.actor.Get()){
            friendly.targetTransform = actor->GetActorTransform();   // where it stands now
        }
        data.friendlies.Add(friendly);
    }
    data.spawnedFriendlyIds = spawnedFriendlyIds;
    data.peacefulStartDone = peacefulStartDone;
    snapshot = FInstancedStruct::Make(data);
    return true;
}

bool USpawnSubsystem::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_SpawnSaveRecord* data = snapshot.GetPtr<FS_SpawnSaveRecord>();
    if(data == nullptr){
        return false;
    }
    regarrisonTimers = data->regarrisonTimers;
    respawnRecords = data->respawnRecords;
    foundPlaces = data->foundPlaces;
    manifest.Reset();
    for(const FS_SpawnedResident& resident : data->residents){
        manifest.Add(resident.npcId, resident);
    }
    friendlyManifest.Reset();
    for(const FS_SpawnedFriendly& friendly : data->friendlies){
        friendlyManifest.Add(friendly.npcId, friendly);
    }
    spawnedFriendlyIds = data->spawnedFriendlyIds;
    peacefulStartDone = data->peacefulStartDone;
    SPAWN_LOG(Log, this, "restored: %d timer(s), %d respawn record(s), %d resident(s), %d friendly NPC(s)", regarrisonTimers.Num(), respawnRecords.Num(),
        manifest.Num(), friendlyManifest.Num());
    return true;
}

bool USpawnSubsystem::migrateSnapshotStep_Implementation(int32 fromVersion, const FInstancedStruct& oldSnapshot, FInstancedStruct& newSnapshot) const{
    return false;   // version 1 is the first
}

bool USpawnSubsystem::contributeToSlotHeader_Implementation(const FS_SaveSlotHeader& display, FS_SaveSlotHeader& contribution) const{
    return false;
}
