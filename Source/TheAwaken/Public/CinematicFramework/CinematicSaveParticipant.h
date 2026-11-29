#pragma once

#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "CinematicSaveParticipant.generated.h"

UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UCinematicSaveParticipant : public USaveParticipantComponent{
    GENERATED_BODY()
public:
    UCinematicSaveParticipant(){
        saveKey = TEXT("Cinematic");   // never rename after release (Doc02 19.3)
        scope = E_SaveScope::Character;
        snapshotVersion = 1;
    }

    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
};
