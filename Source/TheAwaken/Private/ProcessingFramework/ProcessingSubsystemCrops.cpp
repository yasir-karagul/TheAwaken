#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ProcessingFramework/DA_ProcessingRecipe.h"
#include "ProcessingFramework/ProcessingLog.h"
#include "ProcessingFramework/UProcessingSettings.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"
#include "TimeFramework/TimeSubsystem.h"

void UProcessingSubsystem::onDayStartDue(const FS_TimerHandle& handle, int64 gameTime){
    hasDayTimer = false;
    if(const UTimeSubsystem* time = UTimeSubsystem::get(this)){
        // R12 applied this day's calendar before it fired the day-start timers, inside a skip too (R12 3.6).
        processGrowingDay(time->getDaysPassed(), time->getCurrentSeason(), time->isSnowyBlockActive(), gameTime);
    }
    scheduleDayStart();   // tomorrow, if any crop still grows
}

void UProcessingSubsystem::processGrowingDay(int64 rolloverDay, E_Season season, bool isSnowy, int64 dayStartTime){
    if(!isServer()){
        return;
    }
    struct FCropChange{
        FGuid stationId;
        FName recipeId;
        bool becameReady = false;
        bool becamePaused = false;
    };
    TArray<FCropChange> changes;
    const int64 secondsPerDay = UProcessingSettings::get()->gameSecondsPerDay;
    for(TPair<FGuid, FS_ProcessingStationRecord>& pair : stations){
        FS_ActiveProcessingJob& job = pair.Value.job;
        const UDA_ProcessingRecipe* recipe = getRecipe(job.recipeId);
        if(recipe == nullptr || !recipe->isGrowthType || job.remainingInputCount <= 0){
            continue;
        }
        if(rolloverDay < job.plantedDay + 2){
            continue;   // S3-F22: the rollover that ends the partial day of planting never counts, and pauses nothing
        }
        FCropChange change;
        change.stationId = pair.Key;
        change.recipeId = job.recipeId;
        if(FProcessingMath::isGrowingDay(rolloverDay, job.plantedDay, season, isSnowy)){
            // Rain counts as watering: no manual watering, no penalty without rain (A95). The bonus is data, 0 (PD14).
            job.growingDaysLeft = FMath::Max(0, job.growingDaysLeft - 1);
            if(job.isPaused){
                job.isPaused = false;
                job.pauseReasonTag = FGameplayTag();
            }
            if(job.growingDaysLeft == 0){
                // 3.2: Ready, and it waits for a Harvest (no auto-collect).
                job.remainingInputCount = 0;
                job.completedUnits = 1;
                job.oldestReadyTime = dayStartTime;
                job.finishTime = dayStartTime;
                change.becameReady = true;
            }else{
                job.finishTime = dayStartTime + static_cast<int64>(job.growingDaysLeft) * secondsPerDay;
            }
        }else{
            // A98: Winter and Snowy days do not count; the finish moves later by the paused days.
            if(!job.isPaused){
                FProcessingMath::pause(job, dayStartTime, T_Processing_Reason_Season);
                change.becamePaused = true;
            }
            job.finishTime = dayStartTime + static_cast<int64>(job.growingDaysLeft + 1) * secondsPerDay;
        }
        changes.Add(change);
    }
    for(const FCropChange& change : changes){
        afterChange(change.stationId);
    }
    for(const FCropChange& change : changes){
        if(change.becameReady){
            PROCESSING_LOG(Log, this, "Crop %s at %s is ready to harvest", *change.recipeId.ToString(), *change.stationId.ToString());
            raiseJobMessage(T_Processing_JobReady, change.stationId, change.recipeId, FGameplayTag());
        }
        if(change.becamePaused){
            raiseJobMessage(T_Processing_JobInterrupted, change.stationId, change.recipeId, T_Processing_Reason_Season);
        }
    }
}
