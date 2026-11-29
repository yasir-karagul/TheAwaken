// Private/DialogueFramework/DialogueSaveParticipant.cpp
#include "DialogueFramework/DialogueSaveParticipant.h"
#include "DialogueFramework/DialogueComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"

UDialogueSaveParticipant::UDialogueSaveParticipant(){
    saveKey = TEXT("DialogueSeen");   // never rename or reuse after release (Doc02 19.3). Step 10.3 uses this exact string.
    scope = E_SaveScope::World;       // shared by all players (R11 3.8, Doc R13 3.4)
    snapshotVersion = 1;
}

UDialogueSaveParticipant* UDialogueSaveParticipant::find(const UObject* worldContextObject){
    UWorld* world = GEngine != nullptr ? GEngine->GetWorldFromContextObject(worldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
    AGameStateBase* gameState = world != nullptr ? world->GetGameState() : nullptr;
    return gameState != nullptr ? gameState->FindComponentByClass<UDialogueSaveParticipant>() : nullptr;
}

bool UDialogueSaveParticipant::hasSeen(const FGuid& npcId, FName nodeId) const{
    const TSet<FName>* nodes = seen.Find(npcId);
    return nodes != nullptr && nodes->Contains(nodeId);
}

int32 UDialogueSaveParticipant::countSeen() const{
    int32 total = 0;
    for(const TPair<FGuid, TSet<FName>>& pair : seen){
        total += pair.Value.Num();
    }
    return total;
}

bool UDialogueSaveParticipant::markSeen(const FGuid& npcId, FName nodeId){
    if(!npcId.IsValid() || nodeId.IsNone()){
        return false;
    }
    bool alreadyThere = false;
    seen.FindOrAdd(npcId).Add(nodeId, &alreadyThere);   // the out parameter is true when the node was already in the set
    return !alreadyThere;
}

void UDialogueSaveParticipant::clear(){
    seen.Reset();
}

FS_DialogueSeenSaveRecord UDialogueSaveParticipant::getSnapshot() const{
    // Sorted, so two saves of the same state are identical files.
    TArray<FGuid> ids;
    seen.GetKeys(ids);
    ids.Sort([](const FGuid& left, const FGuid& right){
        return left.ToString() < right.ToString();
    });
    FS_DialogueSeenSaveRecord record;
    for(const FGuid& id : ids){
        FS_DialogueSeenEntry entry;
        entry.npcId = id;
        entry.nodeIds = seen.FindChecked(id).Array();
        entry.nodeIds.Sort([](const FName& left, const FName& right){
            return left.LexicalLess(right);
        });
        record.entries.Add(entry);
    }
    return record;
}

void UDialogueSaveParticipant::restore(const FS_DialogueSeenSaveRecord& record){
    seen.Reset();
    for(const FS_DialogueSeenEntry& entry : record.entries){
        if(!entry.npcId.IsValid()){
            UE_LOG(LogAwakenDialogue, Warning, TEXT("Seen-nodes restore: an entry has an invalid NPC id and is skipped."));
            continue;
        }
        for(const FName& nodeId : entry.nodeIds){
            if(!nodeId.IsNone()){
                seen.FindOrAdd(entry.npcId).Add(nodeId);
            }
        }
    }
}

bool UDialogueSaveParticipant::getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const{
    snapshot = FInstancedStruct::Make(getSnapshot());
    return true;
}

bool UDialogueSaveParticipant::restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 /*savedVersion*/){
    // GetPtr, not Get: a missing or renamed struct refuses the restore instead of crashing (same as the Progression participant).
    const FS_DialogueSeenSaveRecord* record = snapshot.GetPtr<FS_DialogueSeenSaveRecord>();
    if(record == nullptr){
        return false;
    }
    restore(*record);
    return true;
}
