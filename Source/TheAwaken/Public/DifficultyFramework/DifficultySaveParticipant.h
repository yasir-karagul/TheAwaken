// Public/DifficultyFramework/DifficultySaveParticipant.h
// World-scope save participant of Doc B13 (Difficulty guide, step 10). It sits on the GameState like
// UTimeSaveParticipant, UWeatherSaveParticipant and UProgressionSaveParticipant: it exists on every
// machine and registers with Save on the host only (USaveParticipantComponent does that).
#pragma once

#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "DifficultySaveParticipant.generated.h"

UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UDifficultySaveParticipant : public USaveParticipantComponent{
    GENERATED_BODY()

public:
    UDifficultySaveParticipant();

    // BlueprintNativeEvent overrides. The _Implementation suffix is Unreal's (Doc02 20.5).
    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
    // Fills the difficulty of the slot list (the Save framework reads it from the World participants).
    virtual bool contributeToSlotHeader_Implementation(const FS_SaveSlotHeader& display, FS_SaveSlotHeader& contribution) const override;
};
