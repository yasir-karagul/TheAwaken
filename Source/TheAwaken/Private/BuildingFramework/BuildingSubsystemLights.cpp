#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/BuildingLightPieceActor.h"
#include "BuildingFramework/BuildingLog.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "BuildingFramework/02Tags/T_BuildingFramework.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "TimeFramework/TimeSubsystem.h"
#include "TimeFramework/04Delegates/D_TimeFramework.h"

float UBuildingSubsystem::computeFuelRemaining(bool isLit, bool requiresFuel, float fuelAtReference, int64 referenceGameTime, int64 now){
    if(!requiresFuel){
        return 0.0f;   // Infinite: no fuel tracking at all
    }
    if(!isLit){
        return fuelAtReference;
    }
    return FMath::Max(0.0f, fuelAtReference - static_cast<float>(now - referenceGameTime));   // burn rate x time (A95 CF6)
}

int64 UBuildingSubsystem::getGameTimeNow() const{
    if(testGameTime.IsSet()){
        return testGameTime.GetValue();
    }
    if(const UTimeSubsystem* time = UTimeSubsystem::get(this)){
        return time->getGameTime();
    }
    const UInventoryServices* services = UInventoryServices::get(this);
    return services != nullptr ? services->getGameTime() : 0;
}

float UBuildingSubsystem::getFuelRemaining(const FGuid& pieceId) const{
    const FS_PieceSaveRecord* record = findPieceRecord(pieceId);
    const UDA_BuildingPieceDefinition* definition = record != nullptr ? getPieceDefinition(record->definitionId) : nullptr;
    if(definition == nullptr){
        return 0.0f;
    }
    return computeFuelRemaining(record->isLit, definition->requiresFuel, record->currentFuelRemaining, record->savedGameTime, getGameTimeNow());
}

void UBuildingSubsystem::raiseLightMessage(const FGuid& pieceId, bool lit) const{
    const FS_PieceSaveRecord* record = findPieceRecord(pieceId);
    const UDA_BuildingPieceDefinition* definition = record != nullptr ? getPieceDefinition(record->definitionId) : nullptr;
    FS_BuildLightMessage message;
    message.pieceId = pieceId;
    message.isInfinite = definition != nullptr && definition->isInfiniteLight();
    broadcast(lit ? T_Building_Light_Lit : T_Building_Light_Extinguished, message);   // server; clients from OnRep
}

FS_BuildCommandResult UBuildingSubsystem::setLightLit(APlayerState* player, const FGuid& pieceId, bool lit, const FS_BuildCheckOptions& options){
    FS_PieceSaveRecord* record = findPieceRecordMutable(pieceId);
    const UDA_BuildingPieceDefinition* definition = record != nullptr ? getPieceDefinition(record->definitionId) : nullptr;
    if(record == nullptr || definition == nullptr || !definition->emitsLight){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
    }
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayer(player, record->transform.GetLocation(), UBuildingSettings::get()->useRange, false, findPieceActor(pieceId));
        if(playerReason.IsValid()){
            return FS_BuildCommandResult::refusal(playerReason);
        }
    }
    if(record->isLit == lit){
        FS_BuildCommandResult unchanged;
        unchanged.id = pieceId;
        return unchanged;
    }
    const int64 now = getGameTimeNow();
    const float fuelNow = computeFuelRemaining(record->isLit, definition->requiresFuel, record->currentFuelRemaining, record->savedGameTime, now);
    if(lit && definition->requiresFuel && fuelNow <= 0.0f){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NoFuel);
    }
    record->currentFuelRemaining = fuelNow;   // stored with a timestamp, never ticked (3.7)
    record->savedGameTime = now;
    record->isLit = lit;
    if(ABuildingLightPieceActor* actor = Cast<ABuildingLightPieceActor>(findPieceActor(pieceId))){
        actor->setLightState(lit, fuelNow, now);
    }
    if(lit && definition->requiresFuel){
        scheduleExtinguish(pieceId);
    }else{
        cancelLightTimer(pieceId);
    }
    raiseLightMessage(pieceId, lit);
    FS_BuildCommandResult result;
    result.id = pieceId;
    return result;
}

FS_BuildCommandResult UBuildingSubsystem::refuelLight(APlayerState* player, const FGuid& pieceId, const FS_BuildCheckOptions& options){
    FS_PieceSaveRecord* record = findPieceRecordMutable(pieceId);
    const UDA_BuildingPieceDefinition* definition = record != nullptr ? getPieceDefinition(record->definitionId) : nullptr;
    if(record == nullptr || definition == nullptr || !definition->emitsLight){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_NotFound);
    }
    if(!definition->requiresFuel){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_ItemNotNeeded);   // Infinite
    }
    if(!options.skipPlayerChecks){
        const FGameplayTag playerReason = checkPlayer(player, record->transform.GetLocation(), UBuildingSettings::get()->useRange, false, findPieceActor(pieceId));
        if(playerReason.IsValid()){
            return FS_BuildCommandResult::refusal(playerReason);
        }
    }
    const int64 now = getGameTimeNow();
    const float fuelNow = computeFuelRemaining(record->isLit, true, record->currentFuelRemaining, record->savedGameTime, now);
    if(fuelNow >= definition->fuelBurnDuration){
        return FS_BuildCommandResult::refusal(T_Building_FailReason_ItemNotNeeded);   // already full
    }
    const TArray<FS_BuildMaterialCost> cost = {FS_BuildMaterialCost{definition->fuelItemId, 1}};
    if(!options.skipCost){
        if(!hasMaterials(player, cost)){
            return FS_BuildCommandResult::refusal(T_Building_FailReason_InsufficientMaterials);
        }
        consumeMaterials(player, cost);   // a carried log first (heavy fuel), then the bag
    }
    record->currentFuelRemaining = FMath::Min(definition->fuelBurnDuration, fuelNow + definition->fuelSecondsPerItem);
    record->savedGameTime = now;
    if(ABuildingLightPieceActor* actor = Cast<ABuildingLightPieceActor>(findPieceActor(pieceId))){
        actor->setLightState(record->isLit, record->currentFuelRemaining, now);
    }
    if(record->isLit){
        scheduleExtinguish(pieceId);   // the finish time moved
    }
    FS_BuildCommandResult result;
    result.id = pieceId;
    result.quantity = 1;
    return result;
}

void UBuildingSubsystem::scheduleExtinguish(const FGuid& pieceId){
    cancelLightTimer(pieceId);
    const FS_PieceSaveRecord* record = findPieceRecord(pieceId);
    UTimeSubsystem* time = UTimeSubsystem::get(this);
    if(record == nullptr || time == nullptr){
        BUILD_LOG(Warning, this, "Light %s: no Doc R12 clock, the fuel end is not scheduled", *pieceId.ToString());
        return;
    }
    // An absolute finish time on the one game clock (Doc02 19.4); a sleep skip reaches it like any other time.
    const int64 finish = record->savedGameTime + FMath::CeilToInt64(record->currentFuelRemaining);
    const FS_TimerHandle handle = time->scheduleAt(finish, FD_TimeDue::CreateUObject(this, &UBuildingSubsystem::onExtinguishDue));
    lightTimers.Add(pieceId, handle);
    lightOfTimer.Add(handle.id, pieceId);
}

void UBuildingSubsystem::onExtinguishDue(const FS_TimerHandle& handle, int64 gameTime){
    FGuid pieceId;
    if(!lightOfTimer.RemoveAndCopyValue(handle.id, pieceId)){
        return;
    }
    lightTimers.Remove(pieceId);
    if(getFuelRemaining(pieceId) <= KINDA_SMALL_NUMBER){
        extinguishLight(pieceId, true, gameTime);   // FuelRemaining reached zero AT gameTime (Doc B10 guide PR4)
    }else{
        scheduleExtinguish(pieceId);      // refuelled in between
    }
}

void UBuildingSubsystem::extinguishLight(const FGuid& pieceId, bool raiseMessage, int64 atGameTime){
    FS_PieceSaveRecord* record = findPieceRecordMutable(pieceId);
    if(record == nullptr){
        return;
    }
    const int64 now = atGameTime >= 0 ? atGameTime : getGameTimeNow();
    record->isLit = false;
    record->currentFuelRemaining = 0.0f;
    record->savedGameTime = now;
    if(ABuildingLightPieceActor* actor = Cast<ABuildingLightPieceActor>(findPieceActor(pieceId))){
        actor->setLightState(false, 0.0f, now);
    }
    if(raiseMessage){
        raiseLightMessage(pieceId, false);
    }
}

void UBuildingSubsystem::cancelLightTimer(const FGuid& pieceId){
    FS_TimerHandle handle;
    if(lightTimers.RemoveAndCopyValue(pieceId, handle)){
        lightOfTimer.Remove(handle.id);
        if(UTimeSubsystem* time = UTimeSubsystem::get(this)){
            time->cancelTimer(handle);
        }
    }
}
