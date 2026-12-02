#include "ProcessingFramework/ProcessingMath.h"
#include "ProcessingFramework/02Tags/T_ProcessingFramework.h"
#include "ItemInventoryFramework/InventoryTime.h"

FS_ProcessingAdvanceResult FProcessingMath::advance(FS_ActiveProcessingJob& job, int64 durationSeconds, int64 to, int64 heatEndTime, int32 outputCapacity){
    FS_ProcessingAdvanceResult result;
    if(job.remainingInputCount <= 0){
        result.isFinished = true;
        return result;
    }
    if(job.isPaused || durationSeconds <= 0){
        return result;
    }
    const int64 runUntil = FMath::Min(to, heatEndTime);
    int64 cursor = job.startTime;
    int64 progress = job.progressSoFar;
    while(job.remainingInputCount > 0 && job.completedUnits < outputCapacity){
        const int64 unitEnd = cursor + (durationSeconds - progress);
        if(unitEnd > runUntil){
            // The unit in progress keeps the time already done (A95, A106).
            progress += FMath::Max<int64>(0, runUntil - cursor);
            cursor = FMath::Max(cursor, runUntil);
            break;
        }
        cursor = unitEnd;
        progress = 0;
        job.remainingInputCount--;
        if(job.completedUnits == 0){
            job.oldestReadyTime = cursor;   // PD11
        }
        job.completedUnits++;
        result.completedNow++;
    }
    job.progressSoFar = progress;
    job.startTime = cursor;
    if(job.remainingInputCount <= 0){
        job.finishTime = cursor;
        result.isFinished = true;
        return result;
    }
    if(job.completedUnits >= outputCapacity){
        pause(job, cursor, T_Processing_Reason_OutputFull);   // 3.4: idles until the output is collected
        result.pausedForOutput = true;
        return result;
    }
    if(heatEndTime <= to){
        pause(job, cursor, T_Processing_Reason_HeatLost);     // 3.3, 3.5: at the moment the heat ended
        result.pausedForHeat = true;
        return result;
    }
    job.finishTime = cursor + (durationSeconds - progress);
    return result;
}

void FProcessingMath::pause(FS_ActiveProcessingJob& job, int64 at, const FGameplayTag& reason){
    job.isPaused = true;
    job.pausedAtTime = at;
    job.startTime = at;
    job.pauseReasonTag = reason;
}

void FProcessingMath::resume(FS_ActiveProcessingJob& job, int64 at, int64 durationSeconds){
    job.isPaused = false;
    job.pauseReasonTag = FGameplayTag();
    job.startTime = at;
    job.finishTime = at + FMath::Max<int64>(0, durationSeconds - job.progressSoFar);
}

bool FProcessingMath::isGrowingDay(int64 rolloverDay, int64 plantedDay, E_Season season, bool isSnowy){
    // S3-F22: the rollover that ends the partial day of planting (plantedDay + 1) never counts.
    if(rolloverDay < plantedDay + 2){
        return false;
    }
    // A95 UD25: Spring, Summer and Fall only; Winter and Snowy days do not count.
    return season != E_Season::Winter && !isSnowy;
}

int64 FProcessingMath::heatEndTime(bool isLit, bool requiresFuel, float fuelAtReference, int64 referenceGameTime){
    if(!isLit){
        return referenceGameTime;   // B01 3.7: an unlit light's record time is the moment it went out (PR4 makes a fuel-out exact)
    }
    if(!requiresFuel){
        return noLimit;
    }
    return referenceGameTime + static_cast<int64>(FMath::CeilToDouble(FMath::Max(0.0f, fuelAtReference)));
}

bool FProcessingMath::isSpoiledAt(int64 readyTime, float spoilTimeHours, int64 now){
    return spoilTimeHours > 0.0f && readyTime + InventoryTime::hoursToGameSeconds(spoilTimeHours) <= now;
}
