// Private/AINPCFramework/NPCRecordSubsystem.cpp
#include "AINPCFramework/NPCRecordSubsystem.h"
#include "AINPCFramework/AINPCLog.h"
#include "AINPCFramework/AIServices.h"
#include "AINPCFramework/BaseAICharacter.h"
#include "AINPCFramework/GoalComponent.h"
#include "AINPCFramework/WeaponSelectionComponent.h"
#include "AINPCFramework/WoundedComponent.h"
#include "SaveFramework/SaveSubsystem.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "StatsFramework/StatsLibrary.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

bool UNPCRecordSubsystem::ShouldCreateSubsystem(UObject* outer) const{
    const UWorld* world = Cast<UWorld>(outer);
    return world != nullptr && world->IsGameWorld() && world->GetNetMode() != NM_Client && Super::ShouldCreateSubsystem(outer);
}

UNPCRecordSubsystem* UNPCRecordSubsystem::get(const UObject* worldContext){
    const UWorld* world = (GEngine != nullptr && worldContext != nullptr) ? GEngine->GetWorldFromContextObject(worldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return world != nullptr ? world->GetSubsystem<UNPCRecordSubsystem>() : nullptr;
}

void UNPCRecordSubsystem::OnWorldBeginPlay(UWorld& inWorld){
    Super::OnWorldBeginPlay(inWorld);
    if(USaveSubsystem* save = inWorld.GetGameInstance() != nullptr ? inWorld.GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr){
        save->registerParticipant(this);
    }
}

void UNPCRecordSubsystem::Deinitialize(){
    if(UWorld* world = GetWorld()){
        if(USaveSubsystem* save = world->GetGameInstance() != nullptr ? world->GetGameInstance()->GetSubsystem<USaveSubsystem>() : nullptr){
            save->unregisterParticipant(this);
        }
    }
    Super::Deinitialize();
}

// ---------- records ----------

void UNPCRecordSubsystem::writeFrom(const ABaseAICharacter& character) const{
    if(!character.getNpcId().IsValid() || character.isDeadNow()){
        return;
    }
    FS_NPCRecord record;
    record.npcId = character.getNpcId();
    record.transform = character.GetActorTransform();
    if(const UGoalComponent* goal = character.getGoal()){
        record.dutyTag = goal->getCurrentDuty();
        record.orderTag = goal->getOrderTag();
        record.orderingPlayerIdentity = goal->getOrderingPlayerIdentity();
        record.basePost = goal->getBasePost();
    }
    if(const UWeaponSelectionComponent* weapons = character.getWeaponSelection()){
        record.weaponPriority = weapons->getPlayerPriority();   // the player-assigned list only
    }
    if(const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(const_cast<ABaseAICharacter*>(&character))){
        record.currentHP = vitals->getCurrentHP() >= vitals->getMaxHP() ? -1.0f : vitals->getCurrentHP();
    }
    if(const UWoundedComponent* wounded = character.getWounded()){
        record.essentialFloorSinceGameTime = wounded->getEssentialFloorSinceGameTime();
    }
    records.Add(record.npcId, record);
}

bool UNPCRecordSubsystem::restoreInto(ABaseAICharacter& character) const{
    const FS_NPCRecord* record = records.Find(character.getNpcId());
    if(record == nullptr){
        return false;
    }
    character.SetActorTransform(record->transform, false, nullptr, ETeleportType::TeleportPhysics);
    if(UGoalComponent* goal = character.getGoal()){
        goal->setBasePost(record->basePost);
        goal->restoreOrder(record->orderTag, record->orderingPlayerIdentity, record->dutyTag);
    }
    if(UWeaponSelectionComponent* weapons = character.getWeaponSelection()){
        weapons->restorePlayerPriority(record->weaponPriority);
    }
    const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(&character);
    if(vitals != nullptr && record->currentHP >= 0.0f){
        // Through Stats (only Stats writes health). No Combat message: a load is not damage.
        UStatsLibrary::modifyHP(&character, record->currentHP - vitals->getCurrentHP(), FGameplayTag(), nullptr);
    }
    if(UWoundedComponent* wounded = character.getWounded()){
        wounded->setEssentialFloorSinceGameTime(record->essentialFloorSinceGameTime);
        wounded->evaluateFromHealth();
        wounded->checkEssentialRecovery();   // the stream-in check (S5-F27)
    }
    AI_LOG(Log, this, "friendly NPC %s restored from its record", *character.getNpcId().ToString());
    return true;
}

const FS_NPCRecord* UNPCRecordSubsystem::findRecord(const FGuid& npcId) const{
    return records.Find(npcId);
}

void UNPCRecordSubsystem::refreshLoaded() const{
    const UAIServices* services = UAIServices::get(this);
    if(services == nullptr){
        return;
    }
    for(const ABaseAICharacter* character : services->getLoadedAI()){
        if(character != nullptr && character->isAIInitialized() && character->isFriendlyToPlayersNow()){
            writeFrom(*character);
        }
    }
}

// ---------- death (3.21, problem 55) ----------

void UNPCRecordSubsystem::recordDeath(const FGuid& npcId){
    records.Remove(npcId);
    deadFriendlyIds.Add(npcId);
}

bool UNPCRecordSubsystem::isDeadFriendly(const FGuid& npcId) const{
    return deadFriendlyIds.Contains(npcId) || relocatedPlacedIds.Contains(npcId);
}

void UNPCRecordSubsystem::clearDeath(const FGuid& npcId){
    deadFriendlyIds.Remove(npcId);
}

void UNPCRecordSubsystem::retirePlacedCopy(const FGuid& npcId){
    relocatedPlacedIds.Add(npcId);
    const UAIServices* services = UAIServices::get(this);
    ABaseAICharacter* loaded = services != nullptr ? services->findLoadedAI(npcId) : nullptr;
    if(loaded != nullptr && !loaded->isSpawnPendingNow()){
        AI_LOG(Log, this, "placed copy of %s retired (R14 spawns it elsewhere)", *npcId.ToString());
        loaded->Destroy();
    }
}

// ---------- save (Doc R13; restore row 10) ----------

FName UNPCRecordSubsystem::getSaveKey_Implementation() const{
    return TEXT("AI.NPCs");   // never rename after release (Doc02 19.3)
}

E_SaveScope UNPCRecordSubsystem::getSaveScope_Implementation() const{
    return E_SaveScope::World;
}

int32 UNPCRecordSubsystem::getSnapshotVersion_Implementation() const{
    return 1;
}

APlayerState* UNPCRecordSubsystem::getSaveOwner_Implementation() const{
    return nullptr;
}

bool UNPCRecordSubsystem::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    refreshLoaded();   // loaded NPCs refreshed first
    FS_NPCSaveRecord data;
    records.GenerateValueArray(data.records);
    data.deadFriendlyIds = deadFriendlyIds;
    data.relocatedPlacedIds = relocatedPlacedIds;
    snapshot = FInstancedStruct::Make(data);
    return true;
}

bool UNPCRecordSubsystem::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_NPCSaveRecord* data = snapshot.GetPtr<FS_NPCSaveRecord>();
    if(data == nullptr){
        return false;
    }
    records.Reset();
    for(const FS_NPCRecord& record : data->records){
        records.Add(record.npcId, record);
    }
    deadFriendlyIds = data->deadFriendlyIds;
    relocatedPlacedIds = data->relocatedPlacedIds;
    // Problem 52: reconcile the actors already loaded. Those still waiting for GameFlow.WorldRestored read their record when they initialize.
    if(const UAIServices* services = UAIServices::get(this)){
        for(ABaseAICharacter* character : services->getLoadedAI()){
            if(character == nullptr || character->isSpawnPendingNow()){
                continue;
            }
            if(isDeadFriendly(character->getNpcId())){
                character->Destroy();
            }else if(character->isAIInitialized()){
                restoreInto(*character);
            }
        }
    }
    AI_LOG(Log, this, "restored %d friendly NPC record(s), %d dead", records.Num(), deadFriendlyIds.Num());
    return true;
}

bool UNPCRecordSubsystem::migrateSnapshotStep_Implementation(int32 fromVersion, const FInstancedStruct& oldSnapshot, FInstancedStruct& newSnapshot) const{
    return false;
}

bool UNPCRecordSubsystem::contributeToSlotHeader_Implementation(const FS_SaveSlotHeader& display, FS_SaveSlotHeader& contribution) const{
    return false;
}

void UNPCRecordSubsystem::resetForTest(){
    records.Reset();
    deadFriendlyIds.Reset();
    relocatedPlacedIds.Reset();
}
