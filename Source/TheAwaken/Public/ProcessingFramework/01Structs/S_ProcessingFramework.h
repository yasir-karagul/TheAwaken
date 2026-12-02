#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "ItemInventoryFramework/01Structs/S_ItemInventoryFramework.h"
#include "S_ProcessingFramework.generated.h"

class AActor;
class UProcessingComponent;

// B10 §6 S_ActiveProcessingJob (A106 S3-F10). Host truth, saved in the World save (3.5). Every time is Doc R12 game time
// (int64 game seconds), never real time.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ActiveProcessingJob{
    GENERATED_BODY()

    // None = the station has no job.
    UPROPERTY(BlueprintReadOnly) FName recipeId;
    UPROPERTY(BlueprintReadOnly) FName inputItemId;
    // The start of the current running stretch. progressSoFar is valid at this moment.
    UPROPERTY(BlueprintReadOnly) int64 startTime = 0;
    // The absolute finish of the unit in progress if nothing interrupts it. A crop: an estimate that moves (A98).
    UPROPERTY(BlueprintReadOnly) int64 finishTime = 0;
    UPROPERTY(BlueprintReadOnly) bool isPaused = false;
    UPROPERTY(BlueprintReadOnly) int64 pausedAtTime = 0;
    // Game seconds already done on the unit in progress ("the time already cooked", A95, A106).
    UPROPERTY(BlueprintReadOnly) int64 progressSoFar = 0;
    // Units not finished yet, the one in progress included (3.4 repeat mode; 1 for a single-shot job).
    UPROPERTY(BlueprintReadOnly) int32 remainingInputCount = 0;
    // Growth jobs only.
    UPROPERTY(BlueprintReadOnly) int32 growingDaysLeft = 0;

    // ---- guide additions ----
    // PD8: finished units waiting to be collected.
    UPROPERTY(BlueprintReadOnly) int32 completedUnits = 0;
    // PD11: the finish time of the oldest uncollected unit, the spoil clock start of the output (R01 3.2a).
    UPROPERTY(BlueprintReadOnly) int64 oldestReadyTime = 0;
    // Why it is paused: Processing.Reason.HeatLost, OutputFull or Season.
    UPROPERTY(BlueprintReadOnly) FGameplayTag pauseReasonTag;
    // PD14: the day count at planting (the partial day never counts, S3-F22).
    UPROPERTY(BlueprintReadOnly) int64 plantedDay = 0;
    // The real input: a stack entry (spoil time kept), or the Portable Container of a boil (PD10).
    UPROPERTY(BlueprintReadOnly) FS_InventoryEntry inputEntry;
    // PD10: the content of that container, copied at save time and rebuilt at restore. R01 saves only inventories under a
    // World root or a player's bag; a pot inside a job is under neither.
    UPROPERTY() TArray<FS_InventoryEntry> containerContents;

    bool hasJob() const{
        return !recipeId.IsNone();
    }
};

// One station's record in the registry (PD1, PD3). Saved.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ProcessingStationRecord{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGuid stationId;
    UPROPERTY(BlueprintReadOnly) FGameplayTagContainer stationTags;
    UPROPERTY(BlueprintReadOnly) bool requiresLitHost = false;
    UPROPERTY(BlueprintReadOnly) int32 outputCapacity = 10;
    // PD2: a Building piece (kind 2), not a designer-placed station. A piece record that vanished without a message
    // (a dev removal) is detected from this (advanceStation).
    UPROPERTY(BlueprintReadOnly) bool isBuildingPiece = false;
    // Where items drop if the station is lost while unloaded (PD16).
    UPROPERTY(BlueprintReadOnly) FVector location = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) FS_ActiveProcessingJob job;
};

// PD17: what every machine needs to show a job (B10 §8: start + duration, not a streamed progress).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ProcessingJobView{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FName recipeId;
    // Processing.State.InProgress, Ready or Paused; empty = no job.
    UPROPERTY(BlueprintReadOnly) FGameplayTag stateTag;
    UPROPERTY(BlueprintReadOnly) FGameplayTag pauseReasonTag;
    UPROPERTY(BlueprintReadOnly) int64 startTime = 0;
    UPROPERTY(BlueprintReadOnly) int64 finishTime = 0;
    UPROPERTY(BlueprintReadOnly) int64 progressSoFar = 0;
    UPROPERTY(BlueprintReadOnly) int32 durationSeconds = 0;
    UPROPERTY(BlueprintReadOnly) int32 completedUnits = 0;
    UPROPERTY(BlueprintReadOnly) int32 remainingInputCount = 0;
    UPROPERTY(BlueprintReadOnly) int32 growingDaysLeft = 0;
};

// B10 §4.1 GetJobProgress.
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ProcessingProgress{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGameplayTag stateTag;
    // 0..1 of the unit in progress (a crop: of its growing days).
    UPROPERTY(BlueprintReadOnly) float fraction = 0.0f;
    // Game seconds left on the unit in progress if nothing interrupts it. A crop: days are in growingDaysLeft.
    UPROPERTY(BlueprintReadOnly) int64 secondsLeft = 0;
    UPROPERTY(BlueprintReadOnly) int32 completedUnits = 0;
    UPROPERTY(BlueprintReadOnly) int32 remainingInputCount = 0;
    UPROPERTY(BlueprintReadOnly) int32 growingDaysLeft = 0;
};

// The result of every command (Doc02 §6: a refusal is a tag, nothing is applied partially).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ProcessingResult{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FGameplayTag failReason;
    // Units inserted, or output units granted.
    UPROPERTY(BlueprintReadOnly) int32 quantity = 0;

    bool succeeded() const{
        return !failReason.IsValid();
    }

    static FS_ProcessingResult refusal(const FGameplayTag& reason){
        FS_ProcessingResult result;
        result.failReason = reason;
        return result;
    }
};

// The World save of this framework (R13 3.4, key Processing.World).
USTRUCT()
struct THEAWAKEN_API FS_ProcessingWorldSnapshot{
    GENERATED_BODY()

    UPROPERTY() TArray<FS_ProcessingStationRecord> stations;
};

// B10 §7: Processing.JobStarted, JobReady, JobInterrupted. Local on every machine (Doc02 19.2).
USTRUCT(BlueprintType)
struct THEAWAKEN_API FS_ProcessingJobMessage{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FName recipeId;
    // The loaded station actor, or null (a station whose area is not loaded on this machine).
    UPROPERTY(BlueprintReadOnly) TObjectPtr<AActor> hostActor = nullptr;
    UPROPERTY(BlueprintReadOnly) FGuid stationId;
    // JobInterrupted: Processing.Reason.*.
    UPROPERTY(BlueprintReadOnly) FGameplayTag reasonTag;
};

// Raised on every machine when a station's job view changes (Blueprint: the crop mesh, the pot steam).
// Lives here, not in D_ProcessingFramework.h: the project's UHT delegate-only-header fix (R01, R05, B07, R02, B09).
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FD_ProcessingJobChanged, UProcessingComponent*, station);
