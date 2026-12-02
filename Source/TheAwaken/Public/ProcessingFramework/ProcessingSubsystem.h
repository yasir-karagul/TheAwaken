#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "ProcessingFramework/ProcessingMath.h"
#include "ProcessingFramework/00Enums/E_ProcessingFramework.h"
#include "ProcessingFramework/01Structs/S_ProcessingFramework.h"
#include "SaveFramework/03Interfaces/BPI_SaveParticipant.h"
#include "TimeFramework/00Enums/E_TimeFramework.h"
#include "TimeFramework/01Structs/S_TimeFramework.h"
#include "ProcessingSubsystem.generated.h"

class APawn;
class APlayerState;
class UDA_ProcessingRecipe;
class UProcessingComponent;
struct FS_BuildLightMessage;
struct FS_BuildPieceMessage;

// PD1: the host registry of B10 3.5. One record per station that has a job; the R13 World participant; the scheduler client.
// UProcessingComponent is the entry point and the replicated view of a loaded station.
UCLASS()
class THEAWAKEN_API UProcessingSubsystem : public UWorldSubsystem, public IBPI_SaveParticipant{
    GENERATED_BODY()

public:
    inline static constexpr int32 currentSnapshotVersion = 1;

    static UProcessingSubsystem* get(const UObject* worldContext);

    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;

    // ---- IBPI_SaveParticipant (Doc R13). Key Processing.World, World scope (R13 3.4: "processing jobs, soil plots and crop growth") ----
    virtual FName getSaveKey_Implementation() const override;
    virtual E_SaveScope getSaveScope_Implementation() const override;
    virtual int32 getSnapshotVersion_Implementation() const override;
    virtual APlayerState* getSaveOwner_Implementation() const override;
    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
    virtual bool migrateSnapshotStep_Implementation(int32 fromVersion, const FInstancedStruct& oldSnapshot, FInstancedStruct& newSnapshot) const override;
    virtual bool contributeToSlotHeader_Implementation(const FS_SaveSlotHeader& display, FS_SaveSlotHeader& contribution) const override;

    // ---- recipes (PR2). Loaded on every machine ----
    const UDA_ProcessingRecipe* getRecipe(FName recipeId) const;
    // The recipe for that item at a station with those tags. isContainerInput: the item is the content of a Portable Container.
    const UDA_ProcessingRecipe* findRecipe(FName processedItemId, const FGameplayTagContainer& stationTags, bool isContainerInput) const;
    void registerRecipe(UDA_ProcessingRecipe* recipe);
    void resetRecipesForTest();
    // Awaken.Processing.Validate (PR15).
    void validateRecipes(TArray<FString>& outErrors) const;

    // ---- stations ----
    // Host: the component of a loaded station reports itself (PR6).
    void onStationLoaded(UProcessingComponent* station);
    void onStationUnloaded(UProcessingComponent* station);
    const FS_ProcessingStationRecord* findStation(const FGuid& stationId) const;
    int32 getActiveJobCount() const;
    // §4.1 GetJobProgress. Host: from the record. Any machine: makeProgress from a replicated view.
    FS_ProcessingProgress getJobProgress(const FGuid& stationId) const;
    FS_ProcessingProgress makeProgress(const FS_ProcessingJobView& view, int64 atTime) const;
    // PD4: the moment the station's heat ends (noLimit = no heat needed; a past time = it is out).
    int64 getHeatEndTime(const FS_ProcessingStationRecord& record) const;
    int64 getHeatEndTimeFor(const FGuid& stationId, bool requiresLitHost) const;

    // ---- §4.1 commands (host). Nothing changes on a refusal (Doc02 §6) ----
    // PR7. BeginJob(InputItemInstance): checks, then starts or tops up the job with an entry the caller already owns.
    // On a refusal the entry stays the caller's.
    FS_ProcessingResult beginJob(UProcessingComponent* station, const FS_InventoryEntry& input);
    // PR7. Takes the item out of the bag (PD9). quantity < 1 = as much as the recipe takes.
    FS_ProcessingResult insertFromBag(APlayerState* player, UProcessingComponent* station, const FS_ItemRef& ref, int32 quantity, const FS_ProcessingCheckOptions& options = FS_ProcessingCheckOptions());
    // PR7. The item in the active carry slot (a log for the sawmill).
    FS_ProcessingResult insertCarried(APawn* pawn, UProcessingComponent* station, const FS_ProcessingCheckOptions& options = FS_ProcessingCheckOptions());
    // PR7. Read-only, every machine (a client checks what it can see).
    FGameplayTag checkInsert(const UProcessingComponent* station, const FS_InventoryEntry& input, const UDA_ProcessingRecipe*& outRecipe, int32& outUnits) const;
    // PR10. CollectJob / Harvest.
    FS_ProcessingResult collectJob(APlayerState* player, UProcessingComponent* station, const FS_ProcessingCheckOptions& options = FS_ProcessingCheckOptions());
    // PR11. The press on a station actor: collect or harvest when something is ready, otherwise insert (PD12).
    FS_ProcessingResult handleStationPress(UProcessingComponent* station, APawn* pawn);
    FGameplayTag checkStationPress(const UProcessingComponent* station, const APawn* pawn) const;

    // ---- the clock (PD6) ----
    // R12 game time (through Building, so B01's testGameTime drives tests too).
    int64 now() const;
    // R12's day count; tests set testDay.
    int64 currentDay() const;
    TOptional<int64> testDay;
    // Tests and dev: every timed station advanced to `time`.
    void processDueAt(int64 time);
    // PR9. The 05:00 rollover that starts day rolloverDay; R12's day-start timer calls it, tests call it directly.
    void processGrowingDay(int64 rolloverDay, E_Season season, bool isSnowy, int64 dayStartTime);

protected:
    bool isServer() const;
    void loadAllRecipes();
    // Message listeners, lazily: the bare automation world has no message router when world subsystems initialise.
    void ensureListeners();
    FS_ProcessingStationRecord& findOrAddStation(const UProcessingComponent& station);
    UProcessingComponent* findLoadedStation(const FGuid& stationId) const;

    // ---- after every change: uses (A92), the view (PD17), the timer, forget an idle record ----
    void afterChange(const FGuid& stationId);
    void updateUses(const FS_ProcessingStationRecord& record, bool hasJob) const;
    void syncView(const FS_ProcessingStationRecord& record) const;
    FS_ProcessingJobView makeView(const FS_ProcessingStationRecord& record) const;
    static FGameplayTag stateOf(const FS_ActiveProcessingJob& job);
    void scheduleStation(const FS_ProcessingStationRecord& record);
    void cancelStationTimer(const FGuid& stationId);
    void onStationDue(const FS_TimerHandle& handle, int64 gameTime);
    void scheduleDayStart();
    void raiseJobMessage(const FGameplayTag& channel, const FGuid& stationId, FName recipeId, const FGameplayTag& reason) const;
    // PD18: after a restore, once every World participant has restored.
    void catchUpAll();

    // ---- PR7 ----
    void startOrTopUp(UProcessingComponent* station, const UDA_ProcessingRecipe& recipe, const FS_InventoryEntry& entry, int32 units);
    FGameplayTag checkPlayerNear(const APawn* pawn, const UProcessingComponent* station) const;
    // ---- PR8 ----
    void advanceStation(const FGuid& stationId, int64 time);
    void convertContainerContents(const FS_ActiveProcessingJob& job, const UDA_ProcessingRecipe& recipe) const;
    void onLightMessage(FGameplayTag channel, const FS_BuildLightMessage& message);
    // ---- PR9 ----
    void onDayStartDue(const FS_TimerHandle& handle, int64 gameTime);
    // ---- PR12 ----
    void onPieceLost(FGameplayTag channel, const FS_BuildPieceMessage& message);
    void dropStationItems(const FS_ProcessingStationRecord& record, const FVector& location) const;

    UPROPERTY() TMap<FName, TObjectPtr<UDA_ProcessingRecipe>> recipes;
    TMultiMap<FName, FName> recipesByInput;
    TMap<FGuid, FS_ProcessingStationRecord> stations;
    TMap<FGuid, TWeakObjectPtr<UProcessingComponent>> loadedStations;
    TMap<FGuid, FS_TimerHandle> stationTimers;
    TMap<FGuid, FGuid> stationOfTimer;
    FS_TimerHandle dayTimer;
    bool hasDayTimer = false;
    FGameplayMessageListenerHandle litHandle;
    FGameplayMessageListenerHandle extinguishedHandle;
    FGameplayMessageListenerHandle collapsedHandle;
    FGameplayMessageListenerHandle destroyedHandle;
};
