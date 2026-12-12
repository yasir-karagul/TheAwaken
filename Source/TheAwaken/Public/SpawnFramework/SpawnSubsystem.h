// Public/SpawnFramework/SpawnSubsystem.h
// Doc R14 §2, §4; guide Steps 5 to 17. The one entry point for world population. Created on the server only (UAwakenServerWorldSubsystem).
// Implements Doc B12's population seam and the R13 World participant "Spawn" (restore row 5b). Split by topic over SpawnSubsystem.cpp,
// SpawnSubsystemZones.cpp, SpawnSubsystemFriendly.cpp, SpawnSubsystemAmbient.cpp and SpawnSubsystemSave.cpp.
#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "GameFrameworkClassTable/AwakenServerWorldSubsystem.h"
#include "AINPCFramework/03Interfaces/BPI_AIPopulationService.h"
#include "SaveFramework/03Interfaces/BPI_SaveParticipant.h"
#include "SpawnFramework/01Structs/S_SpawnFramework.h"
#include "SpawnSubsystem.generated.h"

class ABaseAICharacter;
class ASpawnPoint;
class UDA_FriendlyNPCRoster;
class UDA_NPCProfile;
class UDA_SpawnPointIndex;
class UDA_SpawnWaveDefinition;
class UDA_ZoneGarrison;
class UDifficultyProfile;

UCLASS()
class THEAWAKEN_API USpawnSubsystem : public UAwakenServerWorldSubsystem, public IBPI_AIPopulationService, public IBPI_SaveParticipant{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* outer) const override;
    virtual void OnWorldBeginPlay(UWorld& inWorld) override;
    virtual void Deinitialize() override;

    static USpawnSubsystem* get(const UObject* worldContext);
    bool isServer() const;

    // ---------------- registry and books (Step 5) ----------------
    void registerSpawnPoint(ASpawnPoint* point);
    void unregisterSpawnPoint(ASpawnPoint* point, EEndPlayReason::Type reason);
    ASpawnPoint* findSpawnPoint(const FGuid& spawnPointId) const;
    bool isPointRegistered(const FGuid& spawnPointId) const;
    bool isZoneLoaded(FName zoneId) const;
    TArray<ASpawnPoint*> getRegisteredPoints() const;
    int32 getActivePopulationCount(const FGameplayTag& populationGroupTag) const;   // §4
    int32 countForSource(const FGameplayTag& sourceTag) const;
    FGameplayTag getSourceOf(const AActor* actor) const;

    // ---------------- placement (Step 6) ----------------
    bool isAreaLoaded(const FVector& location) const;
    // §4 CanSpawnAt. The first failure wins: AreaNotLoaded (wait), no ground / no nav mesh (NavMeshInvalid), an overlap (LocationBlocked),
    // a player nearer than minPlayerDistanceCm (LocationBlocked; exactly at it is allowed).
    bool canSpawnAt(const FVector& location, float halfHeight, float radius, float minPlayerDistanceCm, FGameplayTag& failReason) const;
    bool isFoundPlaceUsable(const FVector& location, float halfHeight, float radius) const;
    // 3.13, S5-F22: the found place, else a slot on the ring around the nearest Save Point (or the game start). AreaNotLoaded = keep waiting.
    bool resolveFriendlyPlace(const FTransform& foundTransform, int32 slotIndex, float halfHeight, float radius, FTransform& outTransform, FGameplayTag& failReason) const;
    // Slot n is on ring floor(n / 8) + 1 at angle 45 deg x (n mod 8): no slot stands on the anchor itself.
    static FVector slotOffset(int32 slotIndex, float spacingCm);

    // ---------------- requests and the creation queue (Step 7) ----------------
    FS_SpawnResult requestSpawn(const FS_SpawnRequest& request);
    void processCreationQueue();
    int32 getQueueLength() const{
        return creationQueue.Num();
    }

    // ---------------- budgets (Step 8) ----------------
    int32 getPlayerCount() const;
    float getPlayerCountMultiplier() const;
    static float multiplierFromTable(const UDataTable* table, int32 playerCount);
    int32 getScaledBudget(const UDA_SpawnWaveDefinition& wave) const;
    int32 getScaledCap() const;
    int32 getAmbientTotal() const;
    void recomputePlayerScaling();
    void setPlayerCountOverride(int32 count);

    // ---------------- ambient (Step 9) ----------------
    int32 fillGroup(const FGameplayTag& populationGroupTag);
    void fillAllGroups();
    void runDistanceCheck();

    // ---------------- zones, re-garrison, guards, dungeons (Steps 10 to 13) ----------------
    E_FillResult fillZone(FName zoneId, const FGameplayTag& sourceTag, bool isRegarrison);
    void fillFirstGarrisons();
    void startRegarrison(FName zoneId);
    void runDueRegarrisons(int64 dayCount);
    // Awaken.AI.Regarrison: due now, without the player-distance wait.
    bool forceRegarrison(FName zoneId);
    bool canRegarrisonZone(FName zoneId) const;
    const FS_RegarrisonTimer* findTimer(FName zoneId) const;
    const TArray<FS_RegarrisonTimer>& getTimers() const{
        return regarrisonTimers;
    }
    const TMap<FGuid, FS_SpawnedResident>& getManifest() const{
        return manifest;
    }
    // The guard pool of 3.3 (problem 13), expanded by count. Public for tests.
    TArray<FS_SpawnUnit> buildGuardPool(FName zoneId) const;
    // Kicks the queue for the manifest residents of a zone whose post is registered.
    void queueManifestCreations(FName zoneId);

    // ---------------- friendly NPCs (Step 14) ----------------
    void recordFoundPlace(const FGameplayTag& discoveryTag);
    // One group sleep (Time.SkipAnnounced while a group skip runs), or Awaken.Spawn.CountSleep.
    void countSleep();
    void runDueRespawns();
    void createWaitingFriendlies();
    const TArray<FS_NPCRespawnRecord>& getRespawnRecords() const{
        return respawnRecords;
    }
    const TMap<FGuid, FS_SpawnedFriendly>& getFriendlyManifest() const{
        return friendlyManifest;
    }
    const TMap<FGuid, FTransform>& getFoundPlaces() const{
        return foundPlaces;
    }

    // ---------------- difficulty, Peaceful (Step 15) ----------------
    void onDifficultyChanged();
    void runPeacefulStart();

    // ---------------- despawning (Step 16) ----------------
    // Empty tag = removed; TalkLocked = refused (problem 38).
    FGameplayTag despawnActor(AActor* actor, E_SpawnDespawnReason reason);
    int32 despawnAllForSource(const FGameplayTag& sourceTag);

    // ---------------- world-ready gate (problem 8) and message handlers (public for tests) ----------------
    void handleWorldRestored();
    bool isWorldReady() const{
        return worldReady;
    }
    void handleDayPassed(int64 newDayCount);
    void handleSkipAnnounced();
    void handlePhaseChanged();
    void handleCombatDeath(AActor* victim);
    void handleZoneCleared(FName zoneId);

    // ---------------- IBPI_AIPopulationService (Doc B12; problem 3) ----------------
    virtual int32 requestGuards_Implementation(FGuid checkpointId, FName zoneId, APlayerState* player, int32 count, FVector aroundLocation) override;
    virtual void recreateResidents_Implementation(FName zoneId, const TMap<FGuid, int32>& residentGuardPoints) override;
    virtual void recordNpcDeath_Implementation(FGuid npcId) override;

    // ---------------- IBPI_SaveParticipant (Doc R13; key Spawn, World scope, version 1) ----------------
    virtual FName getSaveKey_Implementation() const override;
    virtual E_SaveScope getSaveScope_Implementation() const override;
    virtual int32 getSnapshotVersion_Implementation() const override;
    virtual APlayerState* getSaveOwner_Implementation() const override;
    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
    virtual bool migrateSnapshotStep_Implementation(int32 fromVersion, const FInstancedStruct& oldSnapshot, FInstancedStruct& newSnapshot) const override;
    virtual bool contributeToSlotHeader_Implementation(const FS_SaveSlotHeader& display, FS_SaveSlotHeader& contribution) const override;

    // ---------------- data ----------------
    const UDifficultyProfile* getDifficultyProfile() const;
    int64 getDaysPassed() const;
    const UDA_ZoneGarrison* findGarrison(FName zoneId) const;
    const UDA_SpawnWaveDefinition* findWave(const FGameplayTag& populationGroupTag) const;
    const UDA_FriendlyNPCRoster* getRoster() const;
    const UDA_SpawnPointIndex* getPointIndex() const;
    TArray<const UDA_ZoneGarrison*> getGarrisons() const;
    TArray<const UDA_SpawnWaveDefinition*> getWaves() const;
    bool isUnitHostile(const FS_SpawnUnit& unit) const;
    static void getUnitCapsule(const FS_SpawnUnit& unit, float& halfHeight, float& radius);
    static UClass* resolveUnitClass(const FS_SpawnUnit& unit);

    // ---------------- tests ----------------
    void resetForTest();
    void setDifficultyProfileOverrideForTest(const UDifficultyProfile* profile);
    void setPlacementChecksSkippedForTest(bool skip){
        skipPlacementChecks = skip;
    }
    void setDaysPassedOverrideForTest(int64 days){
        daysPassedOverride = days;
    }
    void setWorldReadyForTest(bool ready){
        worldReady = ready;
    }
    void registerGarrisonForTest(const UDA_ZoneGarrison* garrison);
    void registerWaveForTest(const UDA_SpawnWaveDefinition* wave);
    void setRosterForTest(const UDA_FriendlyNPCRoster* roster);
    void setPointIndexForTest(const UDA_SpawnPointIndex* index);
    void setPlayerLocationsOverrideForTest(const TArray<FVector>& locations){
        playerLocationsOverride = locations;
        hasPlayerLocationsOverride = true;
    }

private:
    // ---- books ----
    void trackActor(AActor* actor, const FGameplayTag& sourceTag, const FGameplayTag& groupTag, ASpawnPoint* point, bool isDev);
    void untrackActor(AActor* actor);
    UFUNCTION() void onTrackedActorEndPlay(AActor* actor, EEndPlayReason::Type reason);
    void onPointStateChanged(ASpawnPoint* point, E_SpawnPointState newState);

    // ---- creation ----
    void pushCreation(const FS_PendingCreation& pending);
    void kickQueue();
    bool isQueued(const FGuid& npcId) const;
    void afterCreated(const FS_PendingCreation& pending, ABaseAICharacter* actor);
    void handleCreationFailed(const FS_PendingCreation& pending, const FGameplayTag& failReason);
    FS_NPCSpawnContext makeContext(const FS_SpawnUnit& unit, const FGameplayTag& sourceTag, FName zoneId, const FGuid& npcId, int32 guardPointIndex) const;
    static int32 scaleCount(int32 count, float multiplier);
    TArray<ASpawnPoint*> findEligiblePoints(const FGameplayTag& sourceTag, const FGameplayTag& groupTag, FName zoneId, bool& anyCooling) const;

    // ---- zones ----
    TArray<FS_SpawnedResident> planResidents(FName zoneId, const FGameplayTag& sourceTag, const FS_GarrisonStage& stage, float countMultiplier) const;
    bool getPostTransform(const FS_SpawnedResident& resident, FTransform& outTransform) const;
    void queueResident(FS_SpawnedResident& resident);
    void despawnManifestResident(const FGuid& npcId, E_SpawnDespawnReason reason);
    bool hasPendingGuards(FName zoneId) const;
    TArray<FS_GuardPlace> findGuardPlaces(FName zoneId, const FVector& around, const APawn& playerPawn, int32 count, float halfHeight, float radius) const;
    bool hasLineOfSight(const FVector& from, const APawn& playerPawn) const;
    FVector getZoneCentre(FName zoneId, bool& found) const;
    bool isPlayerNear(const FVector& location, float distanceCm) const;
    void runRegarrisonTimer(FS_RegarrisonTimer& timer, bool ignorePlayers);
    FGameplayTag sourceForZone(FName zoneId) const;

    // ---- friendly ----
    void queueFriendly(FS_SpawnedFriendly& friendly);

    // ---- timers ----
    void updateTimers();
    void onPendingTimer();
    void onDistanceTimer();

    // ---- players ----
    TArray<FVector> getPlayerLocations() const;
    void trimToCap();

    // ---- listeners ----
    void bindServerListeners(UWorld& world);
    void unbindServerListeners();

    // ---- data loading ----
    void ensureDataLoaded() const;

    // registry and books
    TMap<FGuid, TWeakObjectPtr<ASpawnPoint>> registeredPoints;
    TMap<FGameplayTag, TSet<TWeakObjectPtr<AActor>>> activeBySource;
    TMap<FGameplayTag, TSet<TWeakObjectPtr<AActor>>> activeByGroup;
    TMap<TWeakObjectPtr<AActor>, FGameplayTag> sourceOfActor;
    TMap<TWeakObjectPtr<AActor>, FGameplayTag> groupOfActor;
    TMap<TWeakObjectPtr<AActor>, FGuid> pointOfActor;
    TSet<TWeakObjectPtr<AActor>> devActors;
    TSet<FGameplayTag> exhaustedGroups;

    // the queue
    UPROPERTY() TArray<FS_PendingCreation> creationQueue;
    bool isQueueArmed = false;

    // saved records (§9)
    TArray<FS_RegarrisonTimer> regarrisonTimers;
    TArray<FS_NPCRespawnRecord> respawnRecords;
    TMap<FGuid, FTransform> foundPlaces;
    TMap<FGuid, FS_SpawnedResident> manifest;
    TMap<FGuid, FS_SpawnedFriendly> friendlyManifest;
    TSet<FGuid> spawnedFriendlyIds;
    bool peacefulStartDone = false;

    // runtime
    bool worldReady = false;
    int64 lastHandledDay = -1;
    int32 playerCountOverride = 0;
    float playerMultiplier = 1.0f;
    int32 slotsClaimedThisRollover = 0;
    int64 daysPassedOverride = -1;
    bool skipPlacementChecks = false;
    TArray<FVector> playerLocationsOverride;
    bool hasPlayerLocationsOverride = false;
    FTimerHandle pendingTimer;
    FTimerHandle distanceTimer;

    // data
    UPROPERTY() TObjectPtr<const UDifficultyProfile> difficultyOverride;
    UPROPERTY() mutable TArray<TObjectPtr<const UDA_ZoneGarrison>> garrisons;
    UPROPERTY() mutable TArray<TObjectPtr<const UDA_SpawnWaveDefinition>> waves;
    UPROPERTY() mutable TObjectPtr<const UDA_FriendlyNPCRoster> roster;
    UPROPERTY() mutable TObjectPtr<const UDA_SpawnPointIndex> pointIndex;
    mutable bool isDataLoaded = false;
    mutable bool warnedNoDifficulty = false;

    // listeners
    TArray<FGameplayMessageListenerHandle> listenerHandles;
    // The router the listeners were registered on (game instance scope). Unregister through it, not the world lookup, which is null
    // while the world tears down (SIM-SPAWN-001).
    TWeakObjectPtr<UGameplayMessageSubsystem> listenerRouter;
};
