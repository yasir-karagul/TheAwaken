#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "SaveFramework/03Interfaces/BPI_SaveParticipant.h"
#include "HarvestCorpseFramework/01Structs/S_HarvestCorpseFramework.h"
#include "TimeFramework/01Structs/S_TimeFramework.h"
#include "HarvestSubsystem.generated.h"

class AActor;
class AHarvestableCorpseActor;
class AHarvestableTreeActor;
class UDA_HarvestProfile;
class USkeletalMesh;
struct FS_DeathMessage;
struct FS_InteractionHoldMessage;

// HD1. Host only in its work (it exists on every machine, like every world subsystem, but listens and decides on the host).
// It does NOT keep a list of corpses (B08 §2). Section 10 makes it the tree registry and the R13 World participant.
UCLASS()
class THEAWAKEN_API UHarvestSubsystem : public UWorldSubsystem, public IBPI_SaveParticipant{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;

    static UHarvestSubsystem* get(const UObject* worldContext);
    bool isServer() const;

    // ---- Corpses (host) ----
    // Combat.Death arrives here (HD2). Public so tests and the dev command can call it without a message router.
    AHarvestableCorpseActor* handleDeath(AActor* victim, AActor* instigator);
    // The spawn itself (HD4). handleDeath and the dev command Awaken.Harvest.SpawnCorpse both use it.
    AHarvestableCorpseActor* spawnCorpse(const UDA_HarvestProfile* profile, const FGameplayTag& archetypeTag, USkeletalMesh* meshAsset,
                                         const FTransform& transform, FName carriedWeaponItemId, const FVector& velocity);
    // B18's hold messages (HD8). Public for the same reason.
    void handleHoldStarted(AActor* player, AActor* target);
    void handleHoldCancelled(AActor* player, AActor* target);

    // ---- Trees (Section 10). Any machine unless marked Host. ----
    void registerTreeActor(AHarvestableTreeActor* tree);
    void unregisterTreeActor(AHarvestableTreeActor* tree);
    // Host: 3.5 "the game time at which it was cut is saved with the tree". False (and nothing recorded) while R12's clock is not
    // ready: a cut with no real cut time would regrow at once on the first evaluation.
    bool recordTreeCut(const AHarvestableTreeActor& tree);
    // Host: HD19. False when there is no stump record.
    bool removeRoot(const AHarvestableTreeActor& tree, AActor* instigator);
    bool removeRootById(const FGuid& treeId, AActor* instigator);

    // Host: the record without an actor (tests, the dev command, a future foliage tree). cutDay and cutGameTime are the R12 values now.
    FS_TreeRecord& addCutRecord(const FGuid& treeId, FName treeTypeId, const FVector& location, float yaw, int64 cutGameTime, int64 cutDay);
    // Host: evaluate every waiting record up to and including this R12 day (HD24). evaluationGameTime is the game time at which
    // that day is evaluated (its day start, from R12's timer); earlier missed days use evaluationGameTime - n x 86400.
    // Public for tests and the dev command.
    void evaluateTreesUpTo(int64 day, int64 evaluationGameTime);
    // Any machine: the state to show for a tree id (host: the record; client: the carrier).
    void getTreeView(const FGuid& treeId, E_TreeState& outState, int32& outStage) const;
    // Any machine: the carrier's OnRep and the host's push call this. previous = what was shown before.
    void applyCutTreeViews(const TArray<FS_CutTreeView>& views, const TArray<FS_CutTreeView>& previous);
    const TMap<FGuid, FS_TreeRecord>& getTreeRecords() const{
        return treeRecords;
    }
    FS_TreeRecord* findTreeRecord(const FGuid& treeId){
        return treeRecords.Find(treeId);
    }
    // Tests: a fixed seed for the regrowth roll (A106 S3-F20 still holds: rolled once, at the cut).
    void setRegrowSeedForTest(int32 seed){
        regrowStream.Initialize(seed);
    }

    // ---- IBPI_SaveParticipant (Doc R13; HD23) ----
    virtual FName getSaveKey_Implementation() const override;
    virtual E_SaveScope getSaveScope_Implementation() const override;
    virtual int32 getSnapshotVersion_Implementation() const override;
    virtual APlayerState* getSaveOwner_Implementation() const override;
    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
    virtual bool migrateSnapshotStep_Implementation(int32 fromVersion, const FInstancedStruct& oldSnapshot, FInstancedStruct& newSnapshot) const override;
    virtual bool contributeToSlotHeader_Implementation(const FS_SaveSlotHeader& display, FS_SaveSlotHeader& contribution) const override;

private:
    void registerListeners(UWorld& world);
    void unregisterListeners();
    static void destroyVictimNextTick(AActor* victim);

    FGameplayMessageListenerHandle deathListener;
    FGameplayMessageListenerHandle holdStartedListener;
    FGameplayMessageListenerHandle holdCancelledListener;

    // ---- HarvestSubsystemTrees.cpp ----
    bool evaluateRecordForDay(FS_TreeRecord& record, int64 day, int64 evaluationGameTime);
    void pushCutTrees();
    void applyToActor(const FGuid& treeId);
    void scheduleNextDay();
    void onDayDue(const FS_TimerHandle& handle, int64 dueGameTime);
    void registerWithSave(UWorld& world);
    bool hasWaitingTree() const;
    bool getClockNow(int64& outDay, int64& outGameTime) const;

    UPROPERTY() TMap<FGuid, FS_TreeRecord> treeRecords;
    TMap<FGuid, TWeakObjectPtr<AHarvestableTreeActor>> treeActors;
    FS_TimerHandle dayTimer;
    int64 scheduledDay = -1;
    int32 clockWaitTicks = 0;
    FRandomStream regrowStream;
};
