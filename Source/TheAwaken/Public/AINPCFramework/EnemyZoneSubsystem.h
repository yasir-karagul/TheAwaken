// Public/AINPCFramework/EnemyZoneSubsystem.h
// PROPOSED (guide). Doc B12 3.19, 3.23; guide Step 21. The zone records B02 asks about at any time, loaded or not, surviving streaming and
// save/reload. Server only. R13 World participant AI.Zones (restore row 5).
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SaveFramework/03Interfaces/BPI_SaveParticipant.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "EnemyZoneSubsystem.generated.h"

class ABaseAICharacter;
class AEnemyZoneActor;
class UDA_EnemyZoneList;

UCLASS()
class THEAWAKEN_API UEnemyZoneSubsystem : public UWorldSubsystem, public IBPI_SaveParticipant{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void OnWorldBeginPlay(UWorld& inWorld) override;
    virtual void Deinitialize() override;

    static UEnemyZoneSubsystem* get(const UObject* worldContext);

    // ---- seeding (always at world begin play; the World restore runs later, problem 52) ----
    void seedFromList(const UDA_EnemyZoneList& list);
    // A zone actor whose id is in no baked list (an unbaked test map): a record from what streams in, with a warning.
    void registerZoneActor(AEnemyZoneActor* zone);

    // ---- residents ----
    // Step 4: links the loaded view, moves a pending id to the residents and stores the guard point (S5-F06).
    void linkLoadedResident(FName zoneId, const FGuid& npcId, ABaseAICharacter* actor, int32 guardPointIndex);
    void unlinkLoadedResident(const FGuid& npcId);
    // R14 (S5-F05): accepted Guard, EnemyZone or Dungeon residents, before any actor exists. id -> guard point (INDEX_NONE = garrison).
    void addPendingResidents(FName zoneId, const TMap<FGuid, int32>& residents);
    E_ZoneState getZoneState(FName zoneId) const;
    // A kill (through UAIServices). Streaming out and R14's despawn never call this (3.23).
    void onResidentDied(const FGuid& npcId);
    // Step 17 (S5-F20): unreachable too long. Stays a resident, not counted for clearing.
    void markResidentLost(const FGuid& npcId);
    bool isZoneClear(FName zoneId) const;
    // R14, after a validated re-garrison: empties the dead and lost sets; returns the lost ids (removed from the residents).
    TArray<FGuid> beginRegarrison(FName zoneId);
    // Step 4: a killed placed resident never comes back (problems 30, 56).
    bool isDeadResident(const FGuid& npcId) const;
    bool isPlacedResident(FName zoneId, const FGuid& npcId) const;
    const FS_ZoneRecord* findRecord(FName zoneId) const;
    FName findZoneOf(const FGuid& npcId) const;
    TArray<FName> getZoneIds() const;
    // Awaken.AI.KillZone: marks every unloaded resident dead in the record (loaded ones die through Combat).
    void markUnloadedResidentsDead(FName zoneId);
    ABaseAICharacter* findLoadedResident(const FGuid& npcId) const;

    // ---- IBPI_SaveParticipant (Doc R13; key AI.Zones, World scope, version 1) ----
    virtual FName getSaveKey_Implementation() const override;
    virtual E_SaveScope getSaveScope_Implementation() const override;
    virtual int32 getSnapshotVersion_Implementation() const override;
    virtual APlayerState* getSaveOwner_Implementation() const override;
    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
    virtual bool migrateSnapshotStep_Implementation(int32 fromVersion, const FInstancedStruct& oldSnapshot, FInstancedStruct& newSnapshot) const override;
    virtual bool contributeToSlotHeader_Implementation(const FS_SaveSlotHeader& display, FS_SaveSlotHeader& contribution) const override;

    // Tests: start empty (no list) and add a zone with placed residents.
    void resetForTest();
    void addZoneForTest(FName zoneId, const TArray<FGuid>& placedResidents);

private:
    void evaluateCleared(FS_ZoneRecord& record);
    void raiseZoneClearedCosmetic(FName zoneId) const;
    void updateCarrier(FName zoneId, bool isCleared) const;
    void indexRecord(const FS_ZoneRecord& record);
    void reconcileLoadedResidents();
    const UDA_EnemyZoneList* findListForWorld() const;

    TMap<FName, FS_ZoneRecord> records;
    TMap<FGuid, FName> zoneByResident;
    TMap<FName, TSet<FGuid>> placedByZone;     // from the baked list (or the zone actor's first stream-in)
    TMap<FName, FVector> zoneCentres;
    TMap<FGuid, TWeakObjectPtr<ABaseAICharacter>> loadedResidents;
};
