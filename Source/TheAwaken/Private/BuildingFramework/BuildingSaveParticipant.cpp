#include "BuildingFramework/BuildingSaveParticipant.h"
#include "BuildingFramework/BuildingSubsystem.h"

UBuildingSaveParticipant::UBuildingSaveParticipant(){
    saveKey = TEXT("Building");     // never rename or reuse after release (Doc02 19.3)
    scope = E_SaveScope::World;     // host only; a client's save covers only its own character (§13, Doc B06)
    snapshotVersion = 1;
}

bool UBuildingSaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    if(building == nullptr || !building->isReadyForSave()){
        return false;   // keep the record the file already has
    }
    FS_BuildingWorldSnapshot data;
    building->getSnapshotForSave(data);
    snapshot = FInstancedStruct::Make(data);
    return true;
}

bool UBuildingSaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_BuildingWorldSnapshot* data = snapshot.GetPtr<FS_BuildingWorldSnapshot>();   // GetPtr: a renamed struct refuses, never crashes
    UBuildingSubsystem* building = UBuildingSubsystem::get(this);
    return data != nullptr && building != nullptr && building->restoreFromSnapshot(*data);
}
