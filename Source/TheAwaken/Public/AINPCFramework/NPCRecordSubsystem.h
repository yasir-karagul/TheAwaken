// Public/AINPCFramework/NPCRecordSubsystem.h
// PROPOSED (guide). Doc B12 §12, 3.21; guide Step 23. Friendly NPCs keep position, duty, orders, weapon list and health across saves and
// streaming. Server only. R13 World participant AI.NPCs (restore row 10). B12 owns behavior state, not persistence mechanics (§0.2).
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SaveFramework/03Interfaces/BPI_SaveParticipant.h"
#include "AINPCFramework/01Structs/S_AINPCFramework.h"
#include "NPCRecordSubsystem.generated.h"

class ABaseAICharacter;

UCLASS()
class THEAWAKEN_API UNPCRecordSubsystem : public UWorldSubsystem, public IBPI_SaveParticipant{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void OnWorldBeginPlay(UWorld& inWorld) override;
    virtual void Deinitialize() override;

    static UNPCRecordSubsystem* get(const UObject* worldContext);

    // Written from the loaded actor at EndPlay (streaming out) and at save time.
    void writeFrom(const ABaseAICharacter& character) const;
    // Read back by the actor at init (Step 4 item 5.8). False when there is no record.
    bool restoreInto(ABaseAICharacter& character) const;
    const FS_NPCRecord* findRecord(const FGuid& npcId) const;

    // ---- death (3.21, problem 55) ----
    void recordDeath(const FGuid& npcId);
    bool isDeadFriendly(const FGuid& npcId) const;
    // Doc R14 guide Step 17: only the killed set (a retired placed copy is not a death: R14 spawned the NPC elsewhere).
    bool isKilledFriendly(const FGuid& npcId) const{
        return deadFriendlyIds.Contains(npcId);
    }
    // R14 respawns the NPC (initializeFromSpawn with a FriendlyNPC source): the id leaves deadFriendlyIds.
    void clearDeath(const FGuid& npcId);
    // R14, before every friendly spawn: the level copy never appears beside R14's spawned one.
    void retirePlacedCopy(const FGuid& npcId);

    // ---- IBPI_SaveParticipant (Doc R13; key AI.NPCs, World scope, version 1) ----
    virtual FName getSaveKey_Implementation() const override;
    virtual E_SaveScope getSaveScope_Implementation() const override;
    virtual int32 getSnapshotVersion_Implementation() const override;
    virtual APlayerState* getSaveOwner_Implementation() const override;
    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
    virtual bool migrateSnapshotStep_Implementation(int32 fromVersion, const FInstancedStruct& oldSnapshot, FInstancedStruct& newSnapshot) const override;
    virtual bool contributeToSlotHeader_Implementation(const FS_SaveSlotHeader& display, FS_SaveSlotHeader& contribution) const override;

    void resetForTest();

private:
    void refreshLoaded() const;

    mutable TMap<FGuid, FS_NPCRecord> records;
    TSet<FGuid> deadFriendlyIds;
    TSet<FGuid> relocatedPlacedIds;
};
