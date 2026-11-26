#include "CinematicFramework/CinematicSaveParticipant.h"
#include "CinematicFramework/01Structs/S_CinematicFramework.h"
#include "CinematicFramework/03Interfaces/BPI_OpeningSceneState.h"

#include "GameFramework/PlayerState.h"

bool UCinematicSaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    const APlayerState* owner = getSaveOwner_Implementation();
    if(owner == nullptr || !owner->GetClass()->ImplementsInterface(UBPI_OpeningSceneState::StaticClass())){
        return false;   // nothing new to say: Save keeps the previous record
    }
    FS_CinematicSaveRecord record;
    record.openingSceneDone = IBPI_OpeningSceneState::Execute_getOpeningSceneDone(owner);
    snapshot = FInstancedStruct::Make(record);
    return true;
}

bool UCinematicSaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_CinematicSaveRecord* record = snapshot.GetPtr<FS_CinematicSaveRecord>();
    APlayerState* owner = getSaveOwner_Implementation();
    if(record == nullptr || owner == nullptr || !owner->GetClass()->ImplementsInterface(UBPI_OpeningSceneState::StaticClass())){
        return false;
    }
    IBPI_OpeningSceneState::Execute_setOpeningSceneDone(owner, record->openingSceneDone);
    return true;
}
