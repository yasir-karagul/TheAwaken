// Public/SurvivalTickFramework/SurvivalSaveParticipant.h
#pragma once

#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "SurvivalSaveParticipant.generated.h"

// Doc B03 section 11, Doc R13 3.3 and 3.4. The Character-scope participant that saves the meters, the illness sources with their time left
// and the blood amount. It sits on the PlayerState next to USurvivalMeterComponent and holds no state itself: it reads and writes the component.
UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API USurvivalSaveParticipant : public USaveParticipantComponent{
    GENERATED_BODY()
public:
    USurvivalSaveParticipant(){
        saveKey = TEXT("Survival.Character");   // never rename or reuse after release (Doc02 19.3)
        scope = E_SaveScope::Character;
        snapshotVersion = 1;
    }

    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
};
