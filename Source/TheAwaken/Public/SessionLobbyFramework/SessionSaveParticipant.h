#pragma once
#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "SessionLobbyFramework/01Structs/S_SessionLobbyFramework.h"
#include "SessionSaveParticipant.generated.h"

/** World-scope participant on the GameState, key Session: the password hash and the ban list (G3, restore step 2b). */
UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API USessionSaveParticipant : public USaveParticipantComponent{
    GENERATED_BODY()

public:
    USessionSaveParticipant();

    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;
};
