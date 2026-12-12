#pragma once

#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "CarryEncumbranceFramework/01Structs/S_CarryEncumbranceFramework.h"
#include "CarrySaveParticipant.generated.h"

// K23 (decision 2026-12-12, option B): what a player carries when a save is taken is kept, as a loose item at the carrier's feet.
// Before, carrying was never saved and a carried item was lost at the next load (B07 3.5, Index A102: this replaces that rule).
// World-scope participant on the GameState, key Carry, restored after the world bags (restore step 11b). After a load the hands
// are empty and the items lie where their carriers stood; from there they follow the loose-item rules (Doc02 19.7).
// Loose items themselves are still never saved (D2): only what was in someone's hands at the save comes back.
UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UCarrySaveParticipant : public USaveParticipantComponent{
    GENERATED_BODY()

public:
    UCarrySaveParticipant();

    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;

    // The record a save would write now (tests).
    FS_CarrySaveRecord captureRecord() const;
};
