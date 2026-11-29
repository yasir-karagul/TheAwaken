#include "CheckpointRespawnFramework/BFL_CheckpointValidation.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "CheckpointRespawnFramework/DA_CheckpointRules.h"

void UBFL_CheckpointValidation::validateRecords(const TArray<FS_CheckpointRecord>& records, const TSet<FName>& dungeonIds, TArray<FString>& outErrors, TArray<FString>& outWarnings){
    TSet<FGuid> seen;
    bool hasMainWorldFriendly = false;
    int32 gameStarts = 0;
    for(const FS_CheckpointRecord& record : records){
        if(!record.checkpointId.IsValid()){
            outErrors.Add(TEXT("a checkpoint has no id (Doc02 19.3)"));
        }else if(seen.Contains(record.checkpointId)){
            outErrors.Add(FString::Printf(TEXT("duplicate checkpoint id %s (Doc02 19.3)"), *record.checkpointId.ToString()));
        }
        seen.Add(record.checkpointId);
        if(record.isGameStartCheckpoint){
            gameStarts++;
            continue;   // not a checkpoint of either type for the search (3.4)
        }
        if(record.dungeonId.IsNone()){
            hasMainWorldFriendly = hasMainWorldFriendly || record.checkpointType == E_CheckpointType::Friendly;
            if(record.checkpointType == E_CheckpointType::Enemy && record.zoneId.IsNone()){
                outWarnings.Add(FString::Printf(TEXT("main-world Enemy checkpoint %s has no zoneId: its base is always treated as clear"), *record.checkpointId.ToString()));
            }
        }else{
            if(!dungeonIds.Contains(record.dungeonId)){
                outErrors.Add(FString::Printf(TEXT("checkpoint %s names dungeon %s, which DT_DungeonDefinition does not list"), *record.checkpointId.ToString(), *record.dungeonId.ToString()));
            }
            if(record.checkpointType != E_CheckpointType::Enemy){
                outErrors.Add(FString::Printf(TEXT("checkpoint %s is Friendly inside dungeon %s: dungeons hold Enemy checkpoints only (3.2)"), *record.checkpointId.ToString(), *record.dungeonId.ToString()));
            }
        }
        if(record.vibe.IsNull()){
            outWarnings.Add(FString::Printf(TEXT("checkpoint %s has no vibe: plain respawn, 3 s escape hold"), *record.checkpointId.ToString()));
        }
    }
    // S2-F15: the main world must have at least one Friendly checkpoint.
    if(!hasMainWorldFriendly){
        outErrors.Add(TEXT("the main world has no Friendly checkpoint (S2-F15)"));
    }
    if(gameStarts != 1){
        outWarnings.Add(FString::Printf(TEXT("%d game-start checkpoints (expected 1; with none the GameMode's PlayerStart is the game start)"), gameStarts));
    }
}

int32 UBFL_CheckpointValidation::validateWorld(const UObject* worldContext, TArray<FString>& outErrors){
    outErrors.Append(UDA_CheckpointRules::get()->validate());
    const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(worldContext);
    if(checkpoints == nullptr){
        outErrors.Add(TEXT("no checkpoint subsystem in this world"));
        return outErrors.Num();
    }
    TArray<FString> warnings;
    validateRecords(checkpoints->getRecords(), checkpoints->getDungeonIds(), outErrors, warnings);
    for(const FString& warning : warnings){
        CHECKPOINT_LOG(Warning, worldContext, "Data check: %s", *warning);
    }
    for(const FString& error : outErrors){
        CHECKPOINT_LOG(Error, worldContext, "Data check: %s", *error);
    }
    return outErrors.Num();
}
