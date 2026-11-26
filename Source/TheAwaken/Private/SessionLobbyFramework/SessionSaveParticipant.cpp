#include "SessionLobbyFramework/SessionSaveParticipant.h"
#include "SessionLobbyFramework/SessionSubsystem.h"

USessionSaveParticipant::USessionSaveParticipant(){
    saveKey = TEXT("Session");   // never rename or reuse after release (Doc02 19.3)
    scope = E_SaveScope::World;
    snapshotVersion = 1;
}

bool USessionSaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    const USessionSubsystem* session = USessionSubsystem::get(this);
    if(session == nullptr || !session->isHost()){
        return false;   // single player, or a guest: Save keeps the record the file already has
    }
    snapshot = FInstancedStruct::Make(session->getSaveRecord());
    return true;
}

bool USessionSaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion){
    const FS_SessionSaveRecord* record = snapshot.GetPtr<FS_SessionSaveRecord>();
    USessionSubsystem* session = USessionSubsystem::get(this);
    if(record == nullptr || session == nullptr){
        return false;
    }
    session->applyRestoredRecord(*record);   // restore step 2b
    return true;
}
