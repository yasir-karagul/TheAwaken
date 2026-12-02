// Private/SpawnFramework/SpawnSubsystemFriendly.cpp
// Doc R14 guide Steps 14 and 15: found places, death records, sleep counting, respawning, friendly streaming and the Peaceful start.
#include "SpawnFramework/SpawnSubsystem.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/DA_NPCProfile.h"
#include "SpawnFramework/SpawnLog.h"
#include "SpawnFramework/USpawnSettings.h"
#include "SpawnFramework/DA_FriendlyNPCRoster.h"
#include "SpawnFramework/02Tags/T_SpawnFramework.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/NPCRecordSubsystem.h"
#include "NPCFramework/NPC_Base.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "DifficultyFramework/DifficultyProfile.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "Engine/World.h"

// ---------- found places (problem 20) ----------

void USpawnSubsystem::recordFoundPlace(const FGameplayTag& discoveryTag){
    if(!isServer()){
        return;
    }
    const UDA_FriendlyNPCRoster* npcRoster = getRoster();
    const FS_FriendlyNPCRosterRow* row = npcRoster != nullptr ? npcRoster->findByDiscoveryTag(discoveryTag) : nullptr;
    if(row == nullptr || foundPlaces.Contains(row->npcId)){
        return;   // not an NPC discovery, or already found: a second discovery changes nothing
    }
    const ABaseAICharacter* loaded = UAINPCLibrary::findByNpcId(this, row->npcId);
    const FTransform place = loaded != nullptr ? loaded->GetActorTransform() : row->placedTransform;
    foundPlaces.Add(row->npcId, place);
    SPAWN_LOG(Log, this, "found place of %s recorded at %s (%s)", *row->npcId.ToString(), *place.GetLocation().ToCompactString(), *discoveryTag.ToString());
}

// ---------- death records (B12 calls this) ----------

void USpawnSubsystem::recordNpcDeath_Implementation(FGuid npcId){
    if(!isServer() || !npcId.IsValid()){
        return;
    }
    spawnedFriendlyIds.Remove(npcId);      // a respawned NPC that dies again is not re-created at the next load
    friendlyManifest.Remove(npcId);
    if(respawnRecords.ContainsByPredicate([&npcId](const FS_NPCRespawnRecord& record){
        return record.npcId == npcId;
    })){
        SPAWN_LOG(Warning, this, "second death report for %s: the existing record is kept", *npcId.ToString());
        return;
    }
    // The rule is read now: a record already written never changes (A102 ST-02).
    const UDifficultyProfile* difficulty = getDifficultyProfile();
    FS_NPCRespawnRecord record;
    record.npcId = npcId;
    if(const FTransform* found = foundPlaces.Find(npcId)){
        record.foundTransform = *found;
    }else if(const FS_FriendlyNPCRosterRow* row = getRoster() != nullptr ? getRoster()->findRow(npcId) : nullptr){
        record.foundTransform = row->placedTransform;   // died undiscovered: its designer-placed start (S5-F22)
    }else if(const ABaseAICharacter* body = UAINPCLibrary::findByNpcId(this, npcId)){
        record.foundTransform = body->GetActorTransform();
    }
    const E_NPCRespawnRule rule = difficulty != nullptr ? difficulty->friendlyNPCRespawnRule : E_NPCRespawnRule::AfterNSleeps;
    switch(rule){
        case E_NPCRespawnRule::Never:
            record.never = true;   // Survival: kept so the debug view and the save show the NPC as gone
            break;
        case E_NPCRespawnRule::AllAtStart:
            record.sleepsRemaining = 1;   // problem 21 default: one sleep, at its found place
            break;
        default:
            record.sleepsRemaining = difficulty != nullptr ? FMath::Max(0, difficulty->sleepCount) : 1;   // 1 Normal, 3 Hard
            break;
    }
    respawnRecords.Add(record);
    SPAWN_LOG(Log, this, "friendly NPC %s died: %s", *npcId.ToString(), record.never ? TEXT("never respawns (Survival)")
        : *FString::Printf(TEXT("respawns after %d sleep(s)"), record.sleepsRemaining));
}

// ---------- sleeps (problem 7) ----------

void USpawnSubsystem::countSleep(){
    int32 counted = 0;
    for(FS_NPCRespawnRecord& record : respawnRecords){
        if(!record.never && record.sleepsRemaining > 0){
            record.sleepsRemaining--;
            counted++;
        }
    }
    SPAWN_LOG(Log, this, "group sleep counted for %d friendly NPC record(s)", counted);
}

// ---------- respawning (Step 14 item 4) ----------

void USpawnSubsystem::runDueRespawns(){
    if(!worldReady){
        return;
    }
    UNPCRecordSubsystem* records = UNPCRecordSubsystem::get(this);
    const UDA_FriendlyNPCRoster* npcRoster = getRoster();
    for(const FS_NPCRespawnRecord& record : respawnRecords){
        if(record.never || record.sleepsRemaining > 0 || friendlyManifest.Contains(record.npcId)){
            continue;
        }
        const FS_FriendlyNPCRosterRow* row = npcRoster != nullptr ? npcRoster->findRow(record.npcId) : nullptr;
        if(row == nullptr || !row->unit.isValid()){
            SPAWN_LOG(Warning, this, "friendly NPC %s is due but has no roster row (run Awaken.Spawn.BuildNPCRoster)", *record.npcId.ToString());
            continue;
        }
        float halfHeight = 0.0f;
        float radius = 0.0f;
        getUnitCapsule(row->unit, halfHeight, radius);
        FTransform place;
        FGameplayTag failReason;
        if(!resolveFriendlyPlace(record.foundTransform, slotsClaimedThisRollover, halfHeight, radius, place, failReason)){
            SPAWN_LOG(Verbose, this, "friendly NPC %s due, waiting: %s", *record.npcId.ToString(), *failReason.ToString());
            continue;   // AreaNotLoaded (normal at a group sleep's rollover): retried by the low-rate timer and the next day
        }
        if(!place.GetLocation().Equals(record.foundTransform.GetLocation(), 1.0f)){
            slotsClaimedThisRollover++;   // a slot of the ring: the next NPC sharing it takes the next slot
        }
        if(records != nullptr){
            records->retirePlacedCopy(record.npcId);   // the level copy never stands beside the respawned one (problems 18, 49)
        }
        FS_SpawnedFriendly& friendly = friendlyManifest.Add(record.npcId);
        friendly.npcId = record.npcId;
        friendly.unit = row->unit;
        friendly.targetTransform = place;
        queueFriendly(friendly);
    }
    updateTimers();
}

void USpawnSubsystem::queueFriendly(FS_SpawnedFriendly& friendly){
    if(friendly.actor.IsValid() || isQueued(friendly.npcId) || !isAreaLoaded(friendly.targetTransform.GetLocation())){
        return;   // created when its area is loaded (problem 16)
    }
    FS_PendingCreation pending;
    pending.unit = friendly.unit;
    pending.transform = friendly.targetTransform;
    pending.owner = E_SpawnCreationOwner::Friendly;
    pending.minPlayerDistanceCm = 0.0f;
    pending.notBeforeTime = GetWorld() != nullptr ? GetWorld()->GetTimeSeconds() : 0.0;
    pending.context = makeContext(friendly.unit, T_Spawn_Source_FriendlyNPC, NAME_None, friendly.npcId, INDEX_NONE);   // keeps its own npcId (R16 3.3)
    pushCreation(pending);   // FriendlyNPC skips the budget and the cap (S5-F04)
}

void USpawnSubsystem::createWaitingFriendlies(){
    if(!worldReady){
        return;
    }
    // After a load: friendly NPCs R14 spawned before, re-created where their B12 record (or their found place) says.
    const UNPCRecordSubsystem* records = UNPCRecordSubsystem::get(this);
    const UDA_FriendlyNPCRoster* npcRoster = getRoster();
    for(const FGuid& npcId : spawnedFriendlyIds){
        const bool hasRecord = respawnRecords.ContainsByPredicate([&npcId](const FS_NPCRespawnRecord& record){
            return record.npcId == npcId;
        });
        if(friendlyManifest.Contains(npcId) || hasRecord || (records != nullptr && records->isKilledFriendly(npcId))){
            continue;
        }
        const FS_FriendlyNPCRosterRow* row = npcRoster != nullptr ? npcRoster->findRow(npcId) : nullptr;
        if(row == nullptr){
            continue;
        }
        FS_SpawnedFriendly& friendly = friendlyManifest.Add(npcId);
        friendly.npcId = npcId;
        friendly.unit = row->unit;
        if(const FS_NPCRecord* saved = records != nullptr ? records->findRecord(npcId) : nullptr){
            friendly.targetTransform = saved->transform;
        }else if(const FTransform* found = foundPlaces.Find(npcId)){
            friendly.targetTransform = *found;
        }else{
            friendly.targetTransform = row->placedTransform;
        }
    }
    for(TPair<FGuid, FS_SpawnedFriendly>& pair : friendlyManifest){
        queueFriendly(pair.Value);
    }
}

// ---------- the Peaceful start (Step 15 item 4) ----------

void USpawnSubsystem::runPeacefulStart(){
    const UDifficultySubsystem* difficulty = UDifficultySubsystem::get(this);
    if(peacefulStartDone || difficulty == nullptr || difficulty->getDifficulty() != E_Difficulty::Peaceful){
        return;
    }
    const UDA_FriendlyNPCRoster* npcRoster = getRoster();
    const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(this);
    UNPCRecordSubsystem* records = UNPCRecordSubsystem::get(this);
    if(npcRoster == nullptr || checkpoints == nullptr){
        return;
    }
    const FTransform start = checkpoints->getGameStartTransform();
    const float spacing = USpawnSettings::get()->npcSlotSpacingCm;
    int32 slot = 0;
    for(const FS_FriendlyNPCRosterRow& row : npcRoster->rows){
        // Story-only NPCs (a HostOnly tree as the class default, R11 3.1) are not placed when quests are off (R16 guide problem 13).
        if(!ANPC_Base::shouldClassExist(this, row.unit.actorClass.LoadSynchronous())){
            continue;
        }
        if(records != nullptr){
            records->retirePlacedCopy(row.npcId);   // also destroys a placed copy that is already loaded (problem 49)
        }
        FS_SpawnedFriendly& friendly = friendlyManifest.Add(row.npcId);
        friendly.npcId = row.npcId;
        friendly.unit = row.unit;
        friendly.targetTransform = FTransform(start.GetRotation(), start.GetLocation() + slotOffset(slot++, spacing));
        foundPlaces.Add(row.npcId, friendly.targetTransform);
    }
    peacefulStartDone = true;   // saved: once per world
    SPAWN_LOG(Log, this, "Peaceful start: %d friendly NPC(s) placed around the game start", slot);
}
