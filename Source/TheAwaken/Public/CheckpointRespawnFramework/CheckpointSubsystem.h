#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "CheckpointRespawnFramework/00Enums/E_CheckpointRespawnFramework.h"
#include "CheckpointRespawnFramework/01Structs/S_CheckpointRespawnFramework.h"
#include "CombatFramework/01Structs/S_CombatFramework.h"
#include "CheckpointSubsystem.generated.h"

class ACheckpointActor;
class APlayerState;

// B02 4.1. One per game world on every machine. The host runs the death flow; every machine can answer the queries.
UCLASS()
class THEAWAKEN_API UCheckpointSubsystem : public UWorldSubsystem{
    GENERATED_BODY()

public:
    static UCheckpointSubsystem* get(const UObject* worldContext);

    virtual bool DoesSupportWorldType(const EWorldType::Type worldType) const override;
    virtual void OnWorldBeginPlay(UWorld& inWorld) override;
    virtual void Deinitialize() override;

    // ---- registry (3.6, CD6) ----
    void registerCheckpointActor(ACheckpointActor* checkpoint);
    void unregisterCheckpointActor(ACheckpointActor* checkpoint);
    const TArray<FS_CheckpointRecord>& getRecords() const;
    const FS_CheckpointRecord* findRecord(const FGuid& checkpointId) const;
    ACheckpointActor* findCheckpointActor(const FGuid& checkpointId) const;
    const TSet<FName>& getDungeonIds() const;
    // Doc R14 guide Step 13: the DT_DungeonDefinition row whose dungeonId field matches (the row name is not used). Null when none.
    const FS_DungeonDefinitionRow* findDungeonRow(FName dungeonId) const;
    // Tests: replace the records.
    void setRecordsForTest(const TArray<FS_CheckpointRecord>& records);
    void setDungeonsForTest(const TArray<FS_DungeonDefinitionRow>& dungeons);

    // ---- queries ----
    // 4.2: the dungeon whose region holds this location, or None (the main world).
    FName findDungeonAt(const FVector& location) const;
    // Pure (tests). 3.2: an enemy killer, or any death inside a dungeon, is an Enemy death; everything else Friendly.
    static E_CheckpointType classify(bool killerIsEnemy, bool insideDungeon);
    // B02 ClassifyDeath. outDungeonId = the death's level context.
    E_CheckpointType classifyDeath(AActor* deadCharacter, AActor* killingInstigator, const FVector& deathLocation, FName& outDungeonId) const;
    // Pure (tests). 3.4: the nearest record of the type in the context (squared straight-line distance); ties to the lowest
    // placementOrder; game-start checkpoints never count. INDEX_NONE when none.
    static int32 pickNearest(const TArray<FS_CheckpointRecord>& records, const FVector& location, E_CheckpointType checkpointType, FName dungeonId);
    // B02 FindNearestCheckpoint. Null when no checkpoint of the type exists in the context.
    const FS_CheckpointRecord* findNearestCheckpoint(const FVector& location, E_CheckpointType checkpointType, FName dungeonId) const;
    // B02 FindGameStartCheckpoint. Null when none is flagged.
    const FS_CheckpointRecord* findGameStartCheckpoint() const;
    // CD25: the flagged checkpoint, else the GameMode's PlayerStart for this controller, else the origin.
    FTransform getGameStartTransform(AController* controller = nullptr) const;

    // ---- Section 5: the entry from Doc R03 (host) ----
    // 3.5 / S2-F05: true when lethal damage should put this player Downed (co-op with someone else connected or away).
    bool shouldUseDowned(const APlayerState* player) const;
    // Tests: force the session kind (true = co-op with others present). Empty = ask Doc B20.
    TOptional<bool> testForceCoopWithOthers;

    // ---- Section 6: death and respawn (host) ----
    // B02 OnCharacterDeath (10.1). Called from the Combat.Death listener; also by the away-return path (CP9).
    void onCharacterDeath(APawn* deadPawn, AActor* killingInstigator);
    // B02 ResolveRespawn (10.2): the bag first, then the arrival.
    void resolveRespawn(APlayerState* player, const FS_DeathResolutionResult& result);
    // Awaken.Death.Force (Doc B22): the whole co-op flow with a chosen type and context, without a real death.
    void forceRespawn(APlayerState* player, E_CheckpointType checkpointType, FName dungeonId);
    bool isArriving(const APlayerState* player) const;
    // Tests: force single-player (true) or co-op (false). Empty = ask Doc B20.
    TOptional<bool> testForceSinglePlayer;

    // ---- Section 9: Doc B20's leave and return (host) ----
    // At the leave, before the PlayerState goes: what B20 keeps with the held state.
    FS_HeldLifeState captureHeldLifeState(const APlayerState* player) const;
    // On a return inside the hold, after B20 spawned the restored pawn: still Downed (the same absolute bleed-out end), still
    // Restrained at the same checkpoint (A97 question 130), or the respawn that was under way (Dead / Arriving) restarts.
    void restoreHeldLifeState(APlayerState* player, const FS_HeldLifeState& held);
    // On a return inside the hold, when the kept pawn's outcome came through IBPI_AwayDeathResolver while the player was away:
    // a bled-out player gets the bag at the death spot and the respawn of 3.2 now; a revived one gets DownedRevivePercent.
    void resolveReturnedPlayer(APlayerState* player, const FS_PendingAwayDeath& outcome);

    // Header addition to UCheckpointSubsystem (public). Pure for the caller: the HP a Character capture should store for this
    // player. A Downed player is written with at least DownedRevivePercent; everyone else with what they have.
    float getHealthForCapture(const APlayerState* player, float currentHP, float maxHP) const;

    // Header addition to UCheckpointSubsystem (public). Host. Doc B17 (Start Again), R13 (a character given by the system) and
    // B20 call it next to R01's startNewCharacter, before the new pawn spawns.
    void resetForNewCharacter(APlayerState* player);

protected:
    void registerCombatListeners();
    void unregisterCombatListeners();
    void onHPDepleted(FGameplayTag channel, const FS_HPDepletedMessage& message);
    // Section 6 fills this; declare it now (the listener is registered here) with the empty body at the end of CP5.3.
    void onCombatDeath(FGameplayTag channel, const FS_DeathMessage& message);
    FGameplayMessageListenerHandle hpDepletedHandle;
    FGameplayMessageListenerHandle deathHandle;   // Section 6

    struct FS_ArrivalRun{
        TWeakObjectPtr<APlayerState> player;
        FS_DeathResolutionResult result;
        E_ArrivalRung rung = E_ArrivalRung::Checkpoint;
        FVector destination = FVector::ZeroVector;
        FRotator facing = FRotator::ZeroRotator;
        double rungStartSeconds = 0.0;
        bool isUnderwater = false;
        bool hasSpawnedPawn = false;
        // The intended respawn point (A98): the chosen checkpoint, or the death spot when none exists. The Save Point rung
        // measures from it.
        FVector intendedLocation = FVector::ZeroVector;
        FTimerHandle timer;
    };

    bool isSinglePlayerSession() const;
    void tryDetachBag(TWeakObjectPtr<APlayerState> player, FS_DeathResolutionResult result, int32 attempt);
    void startArrival(APlayerState* player, const FS_DeathResolutionResult& result);
    // Fills the destination of run.rung; false when that rung has no usable spot (the caller moves on).
    bool prepareRung(FS_ArrivalRun& run);
    // CD8: a new pawn on the first rung, a teleport on later ones.
    void placePlayer(FS_ArrivalRun& run);
    void tickArrival(TWeakObjectPtr<APlayerState> player);
    void finishArrival(FS_ArrivalRun& run);
    void applyRespawnState(APlayerState* player) const;
    // CD12: players tied at, or arriving at, this checkpoint, other than `exclude`.
    int32 countTiedOrArrivingAt(const FGuid& checkpointId, const APlayerState* exclude) const;
    // CD11: an underwater checkpoint still needs ground under it (the seabed) and a free capsule (3.6, S2-F28).
    bool isUnderwaterSpotReady(const FVector& location) const;
    TMap<TWeakObjectPtr<APlayerState>, FS_ArrivalRun> arrivals;

    TSet<TWeakObjectPtr<APlayerState>> pendingBagRetries;
    TSet<TWeakObjectPtr<APlayerState>> abandonedBagRetries;

    void loadRecords(UWorld& world);
    void loadDungeons();

    TArray<FS_CheckpointRecord> records;
    TMap<FGuid, TWeakObjectPtr<ACheckpointActor>> checkpointActors;
    TArray<FS_DungeonDefinitionRow> dungeons;
    TSet<FName> dungeonIds;
};
