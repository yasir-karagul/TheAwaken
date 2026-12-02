#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "CheckpointRespawnFramework/CheckpointActor.h"
#include "CheckpointRespawnFramework/CheckpointLog.h"
#include "CheckpointRespawnFramework/DA_CheckpointList.h"
#include "CheckpointRespawnFramework/UCheckpointSettings.h"
#include "CombatFramework/CombatServices.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"

UCheckpointSubsystem* UCheckpointSubsystem::get(const UObject* worldContext){
    const UWorld* world = worldContext != nullptr ? worldContext->GetWorld() : nullptr;
    return world != nullptr ? world->GetSubsystem<UCheckpointSubsystem>() : nullptr;
}

bool UCheckpointSubsystem::DoesSupportWorldType(const EWorldType::Type worldType) const{
    return worldType == EWorldType::Game || worldType == EWorldType::PIE;
}

void UCheckpointSubsystem::OnWorldBeginPlay(UWorld& inWorld){
    Super::OnWorldBeginPlay(inWorld);
    loadDungeons();
    loadRecords(inWorld);
    registerCombatListeners();
    CHECKPOINT_LOG(Log, this, "Checkpoint framework started: %d checkpoint record(s), %d dungeon(s)", records.Num(), dungeons.Num());
}

void UCheckpointSubsystem::Deinitialize(){
    records.Reset();
    checkpointActors.Reset();
    unregisterCombatListeners();
    Super::Deinitialize();
}

void UCheckpointSubsystem::loadDungeons(){
    dungeons.Reset();
    dungeonIds.Reset();
    const UDataTable* table = UCheckpointSettings::get()->dungeonTable.LoadSynchronous();
    if(table == nullptr){
        return;
    }
    TArray<FS_DungeonDefinitionRow*> rows;
    table->GetAllRows<FS_DungeonDefinitionRow>(TEXT("Checkpoint dungeons"), rows);
    for(const FS_DungeonDefinitionRow* row : rows){
        if(row != nullptr && !row->dungeonId.IsNone()){
            dungeons.Add(*row);
            dungeonIds.Add(row->dungeonId);
        }
    }
}

void UCheckpointSubsystem::loadRecords(UWorld& world){
    // CD6: the list of this map. A PIE world's package name carries a prefix (UEDPIE_0_), so compare the short map names.
    const FString mapName = UWorld::RemovePIEPrefix(world.GetOutermost()->GetName());
    for(const TSoftObjectPtr<UDA_CheckpointList>& listPointer : UCheckpointSettings::get()->checkpointLists){
        const UDA_CheckpointList* list = listPointer.LoadSynchronous();
        if(list != nullptr && list->map.ToSoftObjectPath().GetLongPackageName() == mapName){
            for(const FS_CheckpointRecord& record : list->records){
                if(findRecord(record.checkpointId) == nullptr){
                    records.Add(record);
                }
            }
            return;
        }
    }
}

void UCheckpointSubsystem::registerCheckpointActor(ACheckpointActor* checkpoint){
    if(checkpoint == nullptr || !checkpoint->checkpointId.IsValid()){
        return;
    }
    checkpointActors.Add(checkpoint->checkpointId, checkpoint);
    if(findRecord(checkpoint->checkpointId) == nullptr){
        records.Add(checkpoint->makeRecord());   // a map without a list, or a checkpoint added after the list was built
    }
}

void UCheckpointSubsystem::unregisterCheckpointActor(ACheckpointActor* checkpoint){
    if(checkpoint != nullptr){
        checkpointActors.Remove(checkpoint->checkpointId);
    }
}

const TArray<FS_CheckpointRecord>& UCheckpointSubsystem::getRecords() const{
    return records;
}

const FS_CheckpointRecord* UCheckpointSubsystem::findRecord(const FGuid& checkpointId) const{
    return records.FindByPredicate([&checkpointId](const FS_CheckpointRecord& record){
        return record.checkpointId == checkpointId;
    });
}

ACheckpointActor* UCheckpointSubsystem::findCheckpointActor(const FGuid& checkpointId) const{
    const TWeakObjectPtr<ACheckpointActor>* found = checkpointActors.Find(checkpointId);
    return found != nullptr ? found->Get() : nullptr;
}

const TSet<FName>& UCheckpointSubsystem::getDungeonIds() const{
    return dungeonIds;
}

const FS_DungeonDefinitionRow* UCheckpointSubsystem::findDungeonRow(FName dungeonId) const{
    return dungeons.FindByPredicate([dungeonId](const FS_DungeonDefinitionRow& row){
        return row.dungeonId == dungeonId;
    });
}

void UCheckpointSubsystem::setRecordsForTest(const TArray<FS_CheckpointRecord>& newRecords){
    records = newRecords;
}

void UCheckpointSubsystem::setDungeonsForTest(const TArray<FS_DungeonDefinitionRow>& newDungeons){
    dungeons = newDungeons;
    dungeonIds.Reset();
    for(const FS_DungeonDefinitionRow& row : dungeons){
        dungeonIds.Add(row.dungeonId);
    }
}

FName UCheckpointSubsystem::findDungeonAt(const FVector& location) const{
    for(const FS_DungeonDefinitionRow& row : dungeons){
        for(const FBox& box : row.regionBoxes){
            if(box.IsInsideOrOn(location)){
                return row.dungeonId;
            }
        }
    }
    return NAME_None;
}

E_CheckpointType UCheckpointSubsystem::classify(bool killerIsEnemy, bool insideDungeon){
    return killerIsEnemy || insideDungeon ? E_CheckpointType::Enemy : E_CheckpointType::Friendly;
}

E_CheckpointType UCheckpointSubsystem::classifyDeath(AActor* deadCharacter, AActor* killingInstigator, const FVector& deathLocation, FName& outDungeonId) const{
    outDungeonId = findDungeonAt(deathLocation);
    // CD5: the instigator R03 recorded on the lethal damage, already attributed within its window (S5-F15): a fall or
    // drowning after an enemy's hit, poison an enemy started. A player is never an enemy (3.2: PvP is Friendly).
    const UCombatServices* combat = UCombatServices::get(this);
    const bool killerIsEnemy = killingInstigator != nullptr && killingInstigator != deadCharacter && combat != nullptr && combat->isEnemy(killingInstigator);
    return classify(killerIsEnemy, !outDungeonId.IsNone());
}

int32 UCheckpointSubsystem::pickNearest(const TArray<FS_CheckpointRecord>& candidates, const FVector& location, E_CheckpointType checkpointType, FName dungeonId){
    int32 best = INDEX_NONE;
    double bestDistance = 0.0;
    for(int32 index = 0; index < candidates.Num(); index++){
        const FS_CheckpointRecord& record = candidates[index];
        if(record.isGameStartCheckpoint || record.checkpointType != checkpointType || record.dungeonId != dungeonId){
            continue;
        }
        const double distance = FVector::DistSquared(record.transform.GetLocation(), location);   // no square root (3.4)
        const bool isBetter = best == INDEX_NONE || distance < bestDistance
            || (distance == bestDistance && record.placementOrder < candidates[best].placementOrder);
        if(isBetter){
            best = index;
            bestDistance = distance;
        }
    }
    return best;
}

const FS_CheckpointRecord* UCheckpointSubsystem::findNearestCheckpoint(const FVector& location, E_CheckpointType checkpointType, FName dungeonId) const{
    const int32 index = pickNearest(records, location, checkpointType, dungeonId);
    return index != INDEX_NONE ? &records[index] : nullptr;
}

const FS_CheckpointRecord* UCheckpointSubsystem::findGameStartCheckpoint() const{
    return records.FindByPredicate([](const FS_CheckpointRecord& record){
        return record.isGameStartCheckpoint;
    });
}

FTransform UCheckpointSubsystem::getGameStartTransform(AController* controller) const{
    if(const FS_CheckpointRecord* gameStart = findGameStartCheckpoint()){
        return gameStart->transform;
    }
    UWorld* world = GetWorld();
    AGameModeBase* gameMode = world != nullptr ? world->GetAuthGameMode() : nullptr;
    const AActor* playerStart = gameMode != nullptr ? gameMode->FindPlayerStart(controller) : nullptr;   // the per-controller choice
    return playerStart != nullptr ? playerStart->GetActorTransform() : FTransform::Identity;
}
