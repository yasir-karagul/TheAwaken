// Doc B22 3.4: the Processing dev commands. Non-shipping only. Host unless noted.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "ItemInventoryFramework/UBFL_Inventory.h"
#include "ProcessingFramework/ProcessingComponent.h"
#include "ProcessingFramework/ProcessingLog.h"
#include "ProcessingFramework/ProcessingSubsystem.h"
#include "TimeFramework/TimeSubsystem.h"

// The file-named outer namespace keeps these helpers apart from other DevTools files in a unity build.
namespace ProcessingDevCommands{
namespace{
    APlayerState* resolvePlayer(UWorld* world, const TArray<FString>& arguments, TArray<FString>& outPlain){
        int32 index = 0;
        outPlain.Reset();
        for(const FString& argument : arguments){
            if(argument.Len() > 1 && argument.StartsWith(TEXT("p")) && argument.Mid(1).IsNumeric()){
                index = FCString::Atoi(*argument.Mid(1));
            }else{
                outPlain.Add(argument);
            }
        }
        const AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
        return (gameState != nullptr && gameState->PlayerArray.IsValidIndex(index)) ? gameState->PlayerArray[index].Get() : nullptr;
    }

    UProcessingComponent* nearestStation(UWorld* world, const APawn* pawn){
        UProcessingComponent* best = nullptr;
        float bestDistance = 500.0f;
        for(TActorIterator<AActor> iterator(world); iterator; ++iterator){
            UProcessingComponent* station = UProcessingComponent::findOn(*iterator);
            const float distance = station != nullptr ? FVector::Dist(pawn->GetActorLocation(), iterator->GetActorLocation()) : bestDistance;
            if(distance < bestDistance){
                best = station;
                bestDistance = distance;
            }
        }
        return best;
    }

    bool prepare(UWorld* world, const TArray<FString>& arguments, const TCHAR* usage, APlayerState*& outPlayer, UProcessingComponent*& outStation, UProcessingSubsystem*& outProcessing, TArray<FString>& outPlain){
        outPlayer = resolvePlayer(world, arguments, outPlain);
        APawn* pawn = outPlayer != nullptr ? outPlayer->GetPawn() : nullptr;
        outProcessing = UProcessingSubsystem::get(world);
        outStation = pawn != nullptr ? nearestStation(world, pawn) : nullptr;
        if(!UBFL_Inventory::isServerWorld(world) || outProcessing == nullptr || outStation == nullptr){
            PROCESSING_LOG(Warning, world, "Usage: %s (host; stand within 5 m of a station)", usage);
            return false;
        }
        return true;
    }

    void report(UWorld* world, const TCHAR* what, const FS_ProcessingResult& result){
        const FString outcome = result.succeeded() ? FString::Printf(TEXT("done (%d)"), result.quantity) : FString::Printf(TEXT("refused %s"), *result.failReason.ToString());
        PROCESSING_LOG(Log, world, "%s: %s", what, *outcome);
    }

    void cmdList(const TArray<FString>& arguments, UWorld* world){
        const UProcessingSubsystem* processing = UProcessingSubsystem::get(world);
        if(processing == nullptr || !UBFL_Inventory::isServerWorld(world)){
            PROCESSING_LOG(Warning, world, "Awaken.Processing.List runs on the host");
            return;
        }
        int32 count = 0;
        for(TActorIterator<AActor> iterator(world); iterator; ++iterator){
            const UProcessingComponent* station = UProcessingComponent::findOn(*iterator);
            const FS_ProcessingStationRecord* record = station != nullptr ? processing->findStation(station->getStationId()) : nullptr;
            if(record == nullptr){
                continue;
            }
            const FS_ProcessingProgress progress = processing->getJobProgress(record->stationId);
            PROCESSING_LOG(Log, world, "   %s %s: %s %.0f%%, %d ready, %d left, %d day(s) left%s", *GetNameSafe(*iterator), *record->job.recipeId.ToString(),
                *progress.stateTag.ToString(), progress.fraction * 100.0f, progress.completedUnits, progress.remainingInputCount, progress.growingDaysLeft,
                record->job.isPaused ? *FString::Printf(TEXT(" (paused: %s)"), *record->job.pauseReasonTag.ToString()) : TEXT(""));
            count++;
        }
        PROCESSING_LOG(Log, world, "%d loaded station(s) with a job, %d in the registry", count, processing->getActiveJobCount());
    }

    void cmdInsert(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = nullptr;
        UProcessingComponent* station = nullptr;
        UProcessingSubsystem* processing = nullptr;
        TArray<FString> plain;
        if(!prepare(world, arguments, TEXT("Awaken.Processing.Insert itemId [quantity] [pN]"), player, station, processing, plain) || plain.Num() == 0){
            return;
        }
        FS_ProcessingCheckOptions options;
        options.skipPlayerChecks = true;
        FS_ItemRef ref;
        ref.itemId = FName(*plain[0]);
        report(world, TEXT("Insert"), processing->insertFromBag(player, station, ref, plain.Num() > 1 ? FCString::Atoi(*plain[1]) : 0, options));
    }

    void cmdInsertCarried(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = nullptr;
        UProcessingComponent* station = nullptr;
        UProcessingSubsystem* processing = nullptr;
        TArray<FString> plain;
        if(!prepare(world, arguments, TEXT("Awaken.Processing.InsertCarried [pN]"), player, station, processing, plain)){
            return;
        }
        FS_ProcessingCheckOptions options;
        options.skipPlayerChecks = true;
        report(world, TEXT("InsertCarried"), processing->insertCarried(player->GetPawn(), station, options));
    }

    void cmdCollect(const TArray<FString>& arguments, UWorld* world){
        APlayerState* player = nullptr;
        UProcessingComponent* station = nullptr;
        UProcessingSubsystem* processing = nullptr;
        TArray<FString> plain;
        if(!prepare(world, arguments, TEXT("Awaken.Processing.Collect [pN]"), player, station, processing, plain)){
            return;
        }
        FS_ProcessingCheckOptions options;
        options.skipPlayerChecks = true;
        report(world, TEXT("Collect"), processing->collectJob(player, station, options));
    }

    void cmdGrowDay(const TArray<FString>& arguments, UWorld* world){
        UProcessingSubsystem* processing = UProcessingSubsystem::get(world);
        const UTimeSubsystem* time = UTimeSubsystem::get(world);
        if(processing == nullptr || time == nullptr || !UBFL_Inventory::isServerWorld(world)){
            PROCESSING_LOG(Warning, world, "Awaken.Processing.GrowDay runs on the host with Doc R12's clock");
            return;
        }
        const int32 count = arguments.Num() > 0 ? FMath::Max(1, FCString::Atoi(*arguments[0])) : 1;
        // Dev only: growing days with today's season, far enough ahead that the partial day of any planting is past.
        for(int32 index = 0; index < count; index++){
            processing->processGrowingDay(time->getDaysPassed() + 2 + index, time->getCurrentSeason(), time->isSnowyBlockActive(), processing->now());
        }
        PROCESSING_LOG(Log, world, "%d growing day(s) applied", count);
    }

    void cmdValidate(const TArray<FString>& arguments, UWorld* world){
        const UProcessingSubsystem* processing = UProcessingSubsystem::get(world);
        if(processing == nullptr){
            return;
        }
        TArray<FString> errors;
        processing->validateRecipes(errors);
        for(const FString& error : errors){
            PROCESSING_LOG(Error, world, "%s", *error);
        }
        PROCESSING_LOG(Log, world, "Awaken.Processing.Validate: %d error(s)", errors.Num());
    }

    FAutoConsoleCommandWithWorldAndArgs listCommand(TEXT("Awaken.Processing.List"), TEXT("Every station with a job. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdList));
    FAutoConsoleCommandWithWorldAndArgs insertCommand(TEXT("Awaken.Processing.Insert"), TEXT("Awaken.Processing.Insert itemId [quantity] [pN]: insert from the bag into the nearest station. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdInsert));
    FAutoConsoleCommandWithWorldAndArgs insertCarriedCommand(TEXT("Awaken.Processing.InsertCarried"), TEXT("Awaken.Processing.InsertCarried [pN]: insert the carried item. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdInsertCarried));
    FAutoConsoleCommandWithWorldAndArgs collectCommand(TEXT("Awaken.Processing.Collect"), TEXT("Awaken.Processing.Collect [pN]: collect or harvest at the nearest station. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdCollect));
    FAutoConsoleCommandWithWorldAndArgs growDayCommand(TEXT("Awaken.Processing.GrowDay"), TEXT("Awaken.Processing.GrowDay [count]: apply growing days with the current season. Host."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdGrowDay));
    FAutoConsoleCommandWithWorldAndArgs validateCommand(TEXT("Awaken.Processing.Validate"), TEXT("Checks every recipe against the item catalog."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&cmdValidate));
}
}

#endif
