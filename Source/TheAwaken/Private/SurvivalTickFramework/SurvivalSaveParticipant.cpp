#include "SurvivalTickFramework/SurvivalSaveParticipant.h"
#include "SurvivalTickFramework/SurvivalMeterComponent.h"
#include "SurvivalTickFramework/01Structs/S_SurvivalTickFramework.h"
#include "GameFramework/PlayerState.h"

bool USurvivalSaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    const APlayerState* owner = getSaveOwner_Implementation();
    const USurvivalMeterComponent* meters = owner != nullptr ? owner->FindComponentByClass<USurvivalMeterComponent>() : nullptr;
    FS_SurvivalSaveRecord record;
    if(meters == nullptr || !meters->getSnapshotForSave(record)){
        return false;   // nothing new to say: Save keeps the previous record
    }
    snapshot = FInstancedStruct::Make(record);
    return true;
}

bool USurvivalSaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_SurvivalSaveRecord* record = snapshot.GetPtr<FS_SurvivalSaveRecord>();
    APlayerState* owner = getSaveOwner_Implementation();
    USurvivalMeterComponent* meters = owner != nullptr ? owner->FindComponentByClass<USurvivalMeterComponent>() : nullptr;
    if(record == nullptr || meters == nullptr){
        return false;
    }
    return meters->restoreFromSnapshot(*record);
}
