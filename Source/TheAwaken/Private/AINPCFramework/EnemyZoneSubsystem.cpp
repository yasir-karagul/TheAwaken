// Private/AINPCFramework/EnemyZoneSubsystem.cpp
#include "AINPCFramework/EnemyZoneSubsystem.h"
#include "AINPCFramework/AINPCLibrary.h"
#include "AINPCFramework/AIMessages.h"
#include "AINPCFramework/AINPCLog.h"
#include "AINPCFramework/AIServices.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/DA_EnemyZoneList.h"
#include "AINPCFramework/EnemyZoneActor.h"
#include "AINPCFramework/EnemyZoneCarrierComponent.h"
#include "AINPCFramework/UAINPCSettings.h"
#include "AINPCFramework/02Tags/T_AINPCFramework.h"
#include "AINPCFramework/03Interfaces/BPI_AIPopulationService.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/01Structs/S_CosmeticEventsEnvironmentPresentationFramework.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "SaveFramework/SaveSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

bool UEnemyZoneSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    const UWorld* world = Cast<UWorld>(outer);
    return world != nullptr && world->IsGameWorld() && world->GetNetMode() != NM_Client && Super::ShouldCreateSubsystem(outer);
}

UEnemyZoneSubsystem* UEnemyZoneSubsystem::get(const UObject* worldContext){
    const UWorld* world = (GEngine != nullptr && worldContext != nullptr) ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return world != nullptr ? world->GetSubsystem<UEnemyZoneSubsystem>() : nullptr;
}

void UEnemyZoneSubsystem::OnWorldBeginPlay(UWorld& inWorld){
    Super::OnWorldBeginPlay(inWorld);
    // Seeding always runs here: the World restore runs later and replaces the records (problem 52).
    if(const UDA_EnemyZoneList* list = findListForWorld()){
        seedFromList(*list);
    }
    if(USaveSubsystem* save = inWorld.GetGameInstance() != nullptr ? inWorld.GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr){
        save->registerParticipant(this);
    }
}

void UEnemyZoneSubsystem::Deinitialize(){
    if(UWorld* world = GetWorld()){
        if(USaveSubsystem* save = world->GetGameInstance() != nullptr ? world->GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr){
            save->unregisterParticipant(this);
        }
    }
    Super::Deinitialize();
}

const UDA_EnemyZoneList* UEnemyZoneSubsystem::findListForWorld() const{
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return nullptr;
    }
    const FName mapName(*UWorld::RemovePIEPrefix(world->GetOutermost()->GetName()));
    for(const TSoftObjectPtr<UDA_EnemyZoneList>& soft : UAINPCSettings::get()->zoneLists){
        const UDA_EnemyZoneList* list = soft.LoadSynchronous();
        if(list != nullptr && list->mapName == mapName){
            return list;
        }
    }
    return nullptr;
}

void UEnemyZoneSubsystem::indexRecord(const FS_ZoneRecord& record){
    auto indexIds = [this, &record](const auto& ids){
        for(const auto& id : ids){
            zoneByResident.Add(id, record.zoneId);
        }
    };
    indexIds(record.residentIds);
    indexIds(record.deadIds);
    indexIds(record.retiredPlacedIds);
    indexIds(record.lostIds);
    for(const TPair<FGuid, int32>& pending : record.pendingResidents){
        zoneByResident.Add(pending.Key, record.zoneId);
    }
}

// ---------- seeding ----------

void UEnemyZoneSubsystem::seedFromList(const UDA_EnemyZoneList& list){
    const UDifficultySubsystem* difficulty = UDifficultySubsystem::get(this);
    const bool isPeaceful = difficulty != nullptr && difficulty->getDifficulty() == E_Difficulty::Peaceful;
    for(const FS_EnemyZoneListRow& row : list.zones){
        FS_ZoneRecord record;
        record.zoneId = row.zoneId;
        TSet<FGuid>& placed = placedByZone.FindOrAdd(row.zoneId);
        for(const FGuid& id : row.placedResidentIds){
            placed.Add(id);
            const FGameplayTag* factionTag = row.residentFactions.Find(id);
            if(isPeaceful && factionTag != nullptr && UAINPCLibrary::isFactionHostileToPlayers(this, *factionTag)){
                continue;   // problem 46: a hostile placed resident never exists on Peaceful, so its zone stays Unoccupied
            }
            record.residentIds.Add(id);
        }
        // Unoccupied when the zone has no placed residents: its first residents come from R14 (S5-F30).
        record.state = record.residentIds.Num() > 0 ? E_ZoneState::Occupied : E_ZoneState::Unoccupied;
        zoneCentres.Add(row.zoneId, row.boxTransform.GetLocation());
        records.Add(row.zoneId, record);
        indexRecord(record);
    }
    AI_LOG(Log, this, "enemy zones seeded from %s: %d zone(s)", *list.GetName(), list.zones.Num());
}

void UEnemyZoneSubsystem::registerZoneActor(AEnemyZoneActor* zone){
    if(zone == nullptr || zone->zoneId.IsNone()){
        AI_LOG(Warning, this, "an enemy zone actor has no zoneId");
        return;
    }
    zoneCentres.Add(zone->zoneId, zone->GetActorLocation());
    if(!records.Contains(zone->zoneId)){
        // Not in a baked list (Awaken.AI.BuildZoneList not run for this map): a record from what streams in.
        FS_ZoneRecord record;
        record.zoneId = zone->zoneId;
        records.Add(zone->zoneId, record);
        AI_LOG(Warning, this, "zone %s is in no baked zone list: residents count only once they stream in (run Awaken.AI.BuildZoneList)", *zone->zoneId.ToString());
    }
}

// ---------- residents ----------

void UEnemyZoneSubsystem::linkLoadedResident(FName zoneId, const FGuid& npcId, ABaseAICharacter* actor, int32 guardPointIndex){
    if(zoneId.IsNone() || !npcId.IsValid()){
        return;
    }
    FS_ZoneRecord* record = records.Find(zoneId);
    if(record == nullptr){
        FS_ZoneRecord created;
        created.zoneId = zoneId;
        record = &records.Add(zoneId, created);
        AI_LOG(Warning, this, "resident %s names zone %s, which has no record yet", *npcId.ToString(), *zoneId.ToString());
    }
    if(record->deadIds.Contains(npcId) || record->retiredPlacedIds.Contains(npcId)){
        return;   // never relink a dead one (it destroys itself)
    }
    if(const int32* pendingPoint = record->pendingResidents.Find(npcId)){
        // R14's accepted resident now exists (confirmResident).
        if(*pendingPoint != INDEX_NONE){
            record->residentGuardPoints.Add(npcId, *pendingPoint);
        }
        record->pendingResidents.Remove(npcId);
        record->residentIds.Add(npcId);
    }else if(!record->residentIds.Contains(npcId)){
        record->residentIds.Add(npcId);   // an unbaked placed resident
        if(actor != nullptr && !actor->isSpawnPendingNow()){
            placedByZone.FindOrAdd(zoneId).Add(npcId);
        }
        if(record->state == E_ZoneState::Unoccupied){
            record->state = E_ZoneState::Occupied;
        }
    }
    if(guardPointIndex != INDEX_NONE){
        record->residentGuardPoints.Add(npcId, guardPointIndex);   // S5-F06
    }
    zoneByResident.Add(npcId, zoneId);
    loadedResidents.Add(npcId, actor);
}

void UEnemyZoneSubsystem::unlinkLoadedResident(const FGuid& npcId){
    loadedResidents.Remove(npcId);   // streaming out is not a death (3.23)
}

void UEnemyZoneSubsystem::addPendingResidents(FName zoneId, const TMap<FGuid, int32>& residents){
    if(zoneId.IsNone() || residents.Num() == 0){
        return;
    }
    FS_ZoneRecord& record = records.FindOrAdd(zoneId);
    record.zoneId = zoneId;
    const bool wasCleared = record.state == E_ZoneState::Cleared;
    for(const TPair<FGuid, int32>& resident : residents){
        record.pendingResidents.Add(resident.Key, resident.Value);
        zoneByResident.Add(resident.Key, zoneId);
    }
    record.state = E_ZoneState::Occupied;   // guards count from acceptance (S5-F05)
    if(wasCleared){
        updateCarrier(zoneId, false);   // a zone that was Cleared is no longer cleared; raise nothing
    }
    AI_LOG(Log, this, "zone %s: %d pending resident(s) added", *zoneId.ToString(), residents.Num());
}

E_ZoneState UEnemyZoneSubsystem::getZoneState(FName zoneId) const{
    const FS_ZoneRecord* record = records.Find(zoneId);
    return record != nullptr ? record->state : E_ZoneState::Unoccupied;
}

void UEnemyZoneSubsystem::onResidentDied(const FGuid& npcId){
    const FName* zoneIdPtr = zoneByResident.Find(npcId);
    FS_ZoneRecord* record = zoneIdPtr != nullptr ? records.Find(*zoneIdPtr) : nullptr;
    if(record == nullptr){
        return;   // not a resident: wildlife, a friendly NPC
    }
    const FName zoneId = *zoneIdPtr;
    const bool wasResident = record->residentIds.Remove(npcId) > 0 || record->pendingResidents.Remove(npcId) > 0;
    if(!wasResident){
        return;
    }
    record->deadIds.Add(npcId);
    record->lostIds.Remove(npcId);
    record->residentGuardPoints.Remove(npcId);
    if(isPlacedResident(zoneId, npcId)){
        record->retiredPlacedIds.Add(npcId);   // a re-garrison never brings the level actor back (problem 56)
    }
    loadedResidents.Remove(npcId);
    AI_LOG(Log, this, "zone %s: resident %s died (%d left, %d pending)", *zoneId.ToString(), *npcId.ToString(), record->residentIds.Num(), record->pendingResidents.Num());
    evaluateCleared(*record);
}

void UEnemyZoneSubsystem::markResidentLost(const FGuid& npcId){
    const FName* zoneIdPtr = zoneByResident.Find(npcId);
    FS_ZoneRecord* record = zoneIdPtr != nullptr ? records.Find(*zoneIdPtr) : nullptr;
    if(record == nullptr || !record->residentIds.Contains(npcId) || record->lostIds.Contains(npcId)){
        return;
    }
    record->lostIds.Add(npcId);   // stays in residentIds, so a later kill still finds it
    AI_LOG(Log, this, "zone %s: resident %s lost (unreachable, S5-F20)", *record->zoneId.ToString(), *npcId.ToString());
    evaluateCleared(*record);
}

void UEnemyZoneSubsystem::evaluateCleared(FS_ZoneRecord& record){
    if(record.state != E_ZoneState::Occupied || record.pendingResidents.Num() > 0){
        return;
    }
    for(const FGuid& id : record.residentIds){
        if(!record.lostIds.Contains(id)){
            return;   // a living resident that still counts
        }
    }
    record.state = E_ZoneState::Cleared;
    FS_AIZoneMessage message;
    message.zoneId = record.zoneId;
    AIMessages::raise(this, T_AI_Zone_Cleared, message);   // once: the state check above stops a repeat
    updateCarrier(record.zoneId, true);
    raiseZoneClearedCosmetic(record.zoneId);
    AI_LOG(Log, this, "zone %s cleared", *record.zoneId.ToString());
}

bool UEnemyZoneSubsystem::isZoneClear(FName zoneId) const{
    return getZoneState(zoneId) == E_ZoneState::Cleared;   // the record, never a loaded actor (3.23)
}

TArray<FGuid> UEnemyZoneSubsystem::beginRegarrison(FName zoneId){
    TArray<FGuid> lost;
    FS_ZoneRecord* record = records.Find(zoneId);
    if(record == nullptr){
        return lost;
    }
    lost = record->lostIds.Array();
    for(const FGuid& id : lost){
        record->residentIds.Remove(id);   // a living lost resident must not count beside the new garrison
        record->residentGuardPoints.Remove(id);
    }
    record->deadIds.Reset();   // S5-F09
    record->lostIds.Reset();
    // retiredPlacedIds is kept: the killed level actors stay dead under the new garrison (problem 56).
    AI_LOG(Log, this, "zone %s: re-garrison begins (%d lost id(s) returned)", *zoneId.ToString(), lost.Num());
    return lost;
}

bool UEnemyZoneSubsystem::isDeadResident(const FGuid& npcId) const{
    const FName* zoneId = zoneByResident.Find(npcId);
    const FS_ZoneRecord* record = zoneId != nullptr ? records.Find(*zoneId) : nullptr;
    return record != nullptr && (record->deadIds.Contains(npcId) || record->retiredPlacedIds.Contains(npcId));
}

bool UEnemyZoneSubsystem::isPlacedResident(FName zoneId, const FGuid& npcId) const{
    const TSet<FGuid>* placed = placedByZone.Find(zoneId);
    return placed != nullptr && placed->Contains(npcId);
}

const FS_ZoneRecord* UEnemyZoneSubsystem::findRecord(FName zoneId) const{
    return records.Find(zoneId);
}

FName UEnemyZoneSubsystem::findZoneOf(const FGuid& npcId) const{
    const FName* zoneId = zoneByResident.Find(npcId);
    return zoneId != nullptr ? *zoneId : NAME_None;
}

TArray<FName> UEnemyZoneSubsystem::getZoneIds() const{
    TArray<FName> ids;
    records.GetKeys(ids);
    return ids;
}

ABaseAICharacter* UEnemyZoneSubsystem::findLoadedResident(const FGuid& npcId) const{
    const TWeakObjectPtr<ABaseAICharacter>* found = loadedResidents.Find(npcId);
    return found != nullptr ? found->Get() : nullptr;
}

void UEnemyZoneSubsystem::markUnloadedResidentsDead(FName zoneId){
    const FS_ZoneRecord* record = records.Find(zoneId);
    if(record == nullptr){
        return;
    }
    TArray<FGuid> unloaded;
    for(const FGuid& id : record->residentIds){
        if(findLoadedResident(id) == nullptr){
            unloaded.Add(id);
        }
    }
    for(const TPair<FGuid, int32>& pending : record->pendingResidents){
        if(findLoadedResident(pending.Key) == nullptr){
            unloaded.Add(pending.Key);
        }
    }
    for(const FGuid& id : unloaded){
        onResidentDied(id);
    }
}

void UEnemyZoneSubsystem::updateCarrier(FName zoneId, bool isCleared) const{
    if(UEnemyZoneCarrierComponent* carrier = UEnemyZoneCarrierComponent::find(this)){
        carrier->setCleared(zoneId, isCleared);
    }
}

void UEnemyZoneSubsystem::raiseZoneClearedCosmetic(FName zoneId) const{
    UCosmeticEventSubsystem* cosmetic = UCosmeticEventSubsystem::get(this);
    if(cosmetic == nullptr){
        return;
    }
    FS_CosmeticEvent event;
    event.eventTag = T_Cosmetic_Event_AI_ZoneCleared;
    const FVector* centre = zoneCentres.Find(zoneId);
    event.location = centre != nullptr ? *centre : FVector::ZeroVector;   // at the zone's centre (A89)
    cosmetic->raiseCosmeticEvent(event);
}

// ---------- save (Doc R13; restore row 5) ----------

FName UEnemyZoneSubsystem::getSaveKey_Implementation() const{
    return TEXT("AI.Zones");   // never rename after release (Doc02 19.3)
}

E_SaveScope UEnemyZoneSubsystem::getSaveScope_Implementation() const{
    return E_SaveScope::World;
}

int32 UEnemyZoneSubsystem::getSnapshotVersion_Implementation() const{
    return 1;
}

APlayerState* UEnemyZoneSubsystem::getSaveOwner_Implementation() const{
    return nullptr;
}

bool UEnemyZoneSubsystem::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    FS_ZoneSaveRecord data;
    records.GenerateValueArray(data.zones);
    snapshot = FInstancedStruct::Make(data);   // an empty list is a valid record
    return true;
}

bool UEnemyZoneSubsystem::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_ZoneSaveRecord* data = snapshot.GetPtr<FS_ZoneSaveRecord>();
    if(data == nullptr){
        return false;
    }
    records.Reset();
    zoneByResident.Reset();
    TArray<FName> cleared;
    for(const FS_ZoneRecord& record : data->zones){
        records.Add(record.zoneId, record);
        indexRecord(record);
        if(record.state == E_ZoneState::Cleared){
            cleared.Add(record.zoneId);
        }
    }
    if(UEnemyZoneCarrierComponent* carrier = UEnemyZoneCarrierComponent::find(this)){
        carrier->setAll(cleared);
    }
    reconcileLoadedResidents();
    // A87 item 27, S5-F18: R14 re-creates its own residents from its manifest at GameFlow.WorldRestored; this call is only a hint.
    if(UAIServices* services = UAIServices::get(this)){
        if(UObject* population = services->getPopulationService()){
            for(const TPair<FName, FS_ZoneRecord>& pair : records){
                TMap<FGuid, int32> created = pair.Value.residentGuardPoints;
                for(const FGuid& id : pair.Value.residentIds){
                    if(!isPlacedResident(pair.Key, id) && !created.Contains(id)){
                        created.Add(id, INDEX_NONE);
                    }
                }
                for(const TPair<FGuid, int32>& pending : pair.Value.pendingResidents){
                    created.Add(pending.Key, pending.Value);
                }
                if(created.Num() > 0){
                    IBPI_AIPopulationService::Execute_recreateResidents(population, pair.Key, created);
                }
            }
        }
    }
    AI_LOG(Log, this, "restored %d enemy zone record(s)", records.Num());
    return true;
}

void UEnemyZoneSubsystem::reconcileLoadedResidents(){
    // Problem 52: the restore runs after every level actor began play. A loaded resident that is dead or retired destroys itself; the rest
    // are relinked to their records.
    TArray<ABaseAICharacter*> loaded;
    if(const UAIServices* services = UAIServices::get(this)){
        loaded = services->getLoadedAI();
    }
    for(ABaseAICharacter* character : loaded){
        if(character == nullptr || character->isSpawnPendingNow()){
            continue;
        }
        const FGuid id = character->getNpcId();
        if(isDeadResident(id)){
            AI_LOG(Log, this, "resident %s is dead in the restored record: removed", *id.ToString());
            character->Destroy();
            continue;
        }
        if(character->isAIInitialized() && !character->getZoneId().IsNone()){
            linkLoadedResident(character->getZoneId(), id, character, INDEX_NONE);
        }
    }
}

bool UEnemyZoneSubsystem::migrateSnapshotStep_Implementation(int32 fromVersion, const FInstancedStruct& oldSnapshot, FInstancedStruct& newSnapshot) const{
    return false;   // version 1 is the first
}

bool UEnemyZoneSubsystem::contributeToSlotHeader_Implementation(const FS_SaveSlotHeader& display, FS_SaveSlotHeader& contribution) const{
    return false;
}

// ---------- tests ----------

void UEnemyZoneSubsystem::resetForTest(){
    records.Reset();
    zoneByResident.Reset();
    placedByZone.Reset();
    zoneCentres.Reset();
    loadedResidents.Reset();
}

void UEnemyZoneSubsystem::addZoneForTest(FName zoneId, const TArray<FGuid>& placedResidents){
    FS_ZoneRecord record;
    record.zoneId = zoneId;
    for(const FGuid& id : placedResidents){
        record.residentIds.Add(id);
        placedByZone.FindOrAdd(zoneId).Add(id);
    }
    record.state = placedResidents.Num() > 0 ? E_ZoneState::Occupied : E_ZoneState::Unoccupied;
    records.Add(zoneId, record);
    indexRecord(record);
}
