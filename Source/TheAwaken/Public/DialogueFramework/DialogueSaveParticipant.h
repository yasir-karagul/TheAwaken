// Public/DialogueFramework/DialogueSaveParticipant.h
// The granting nodes reached, per NPC (R11 3.8: the set is for grants only, G3). Host only. The component is the store AND the Save participant, because the set has no
// replication and no other logic (GUIDE CHOICE G3). Sits on AAwakenGameState next to the Progression participant.
#pragma once

#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "DialogueFramework/01Structs/S_DialogueFramework.h"
#include "DialogueSaveParticipant.generated.h"

UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UDialogueSaveParticipant : public USaveParticipantComponent{
    GENERATED_BODY()

public:
    UDialogueSaveParticipant();

    // Finds the component on the GameState. nullptr when there is no world or no GameState yet.
    static UDialogueSaveParticipant* find(const UObject* worldContextObject);

    // ---- Queries ----
    bool hasSeen(const FGuid& npcId, FName nodeId) const;
    int32 countSeen() const;

    // ---- Commands, host only ----
    // Records a reached node. Returns true when it was new.
    bool markSeen(const FGuid& npcId, FName nodeId);
    void clear();

    // ---- Save contract (Doc02 9) ----
    FS_DialogueSeenSaveRecord getSnapshot() const;
    void restore(const FS_DialogueSeenSaveRecord& record);

    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;

private:
    // Host only. Not replicated, never read by a client.
    TMap<FGuid, TSet<FName>> seen;
};
