// Private/DifficultyFramework/DifficultySaveParticipant.cpp
#include "DifficultyFramework/DifficultySaveParticipant.h"
#include "DifficultyFramework/DifficultySubsystem.h"
#include "DifficultyFramework/01Structs/S_DifficultyFramework.h"

UDifficultySaveParticipant::UDifficultySaveParticipant(){
    saveKey = TEXT("Difficulty");   // never rename or reuse after release (Doc02 19.3)
    scope = E_SaveScope::World;     // one value for the whole world, Doc R13 3.4
    snapshotVersion = 1;
}

bool UDifficultySaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    const UDifficultySubsystem* difficulty = UDifficultySubsystem::get(this);
    if(difficulty == nullptr){
        return false;   // nothing new to say: Save keeps the previous record
    }

    snapshot = FInstancedStruct::Make(difficulty->getSnapshotForSave());
    return true;
}

bool UDifficultySaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 /*savedVersion*/){
    // GetPtr, not Get: a missing or renamed struct returns null and refuses the restore instead of crashing.
    const FS_DifficultySaveRecord* record = snapshot.GetPtr<FS_DifficultySaveRecord>();
    UDifficultySubsystem* difficulty = UDifficultySubsystem::get(this);
    if(record == nullptr || difficulty == nullptr){
        return false;
    }

    // Restore step 2 (Doc B06 3.6): this forwards to applyLoadedDifficulty, the single restore path.
    difficulty->restoreFromSnapshot(*record);
    return true;
}

bool UDifficultySaveParticipant::contributeToSlotHeader_Implementation(const FS_SaveSlotHeader& display, FS_SaveSlotHeader& contribution) const{
    const UDifficultySubsystem* difficulty = UDifficultySubsystem::get(this);
    if(difficulty == nullptr){
        return false;
    }

    contribution.difficultyTag = UDifficultySubsystem::getTagFor(difficulty->getDifficulty());
    return true;
}
