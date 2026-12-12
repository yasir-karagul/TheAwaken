#include "StatsFramework/VitalsSaveParticipant.h"
#include "StatsFramework/StatsLibrary.h"
#include "StatsFramework/AS_CoreVitals.h"
#include "AbilityActionFramework/TimedEffectLibrary.h"
#include "CheckpointRespawnFramework/CheckpointSubsystem.h"
#include "GameFramework/PlayerState.h"

bool UVitalsSaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    APlayerState* owner = getSaveOwner_Implementation();
    if(owner == nullptr){
        return false;
    }
    FS_VitalsSaveRecord record;
    record.stats = UStatsLibrary::getSnapshotForSave(owner);
    // Doc B02: a Downed player is written with at least DownedRevivePercent, so a load never brings them back at near-zero health.
    if(const UCheckpointSubsystem* checkpoints = UCheckpointSubsystem::get(owner)){
        const UAS_CoreVitals* vitals = UStatsLibrary::getVitals(owner);
        if(vitals != nullptr){
            record.stats.currentHP = checkpoints->getHealthForCapture(owner, record.stats.currentHP, vitals->getMaxHP());
        }
    }
    record.timedEffects = UTimedEffectLibrary::getSnapshotForSave(owner);
    snapshot = FInstancedStruct::Make(record);
    return true;
}

bool UVitalsSaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_VitalsSaveRecord* record = snapshot.GetPtr<FS_VitalsSaveRecord>();
    APlayerState* owner = getSaveOwner_Implementation();
    if(record == nullptr || owner == nullptr){
        return false;
    }
    UTimedEffectLibrary::restoreFromSnapshot(owner, record->timedEffects);   // first: they can lower the maximums (IG15)
    UStatsLibrary::restoreFromSnapshot(owner, record->stats);
    return true;
}
