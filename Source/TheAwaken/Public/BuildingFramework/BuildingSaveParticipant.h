#pragma once

#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "BuildingSaveParticipant.generated.h"

// B01 §13: Building's World-scope save participant (key Building). On AAwakenGameState; registers with Save on the host only.
UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UBuildingSaveParticipant : public USaveParticipantComponent{
    GENERATED_BODY()

public:
    UBuildingSaveParticipant();

    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
};
