#pragma once
#include "CoreMinimal.h"
#include "StructUtils/InstancedStruct.h"
#include "SaveFramework/SaveParticipantComponent.h"
#include "GameFlowPositionSaveParticipant.generated.h"

/** Character-scope save participant of Doc B06 (R13 3.4: "Position and rotation", owner B06). Sits on the PlayerState.
 *  It stores where the player stands. On restore it only REMEMBERS the position: the pawn does not exist yet (Step 12, P3 spawns it there). */
UCLASS(ClassGroup = (Save), meta = (BlueprintSpawnableComponent))
class THEAWAKEN_API UGameFlowPositionSaveParticipant : public USaveParticipantComponent{
    GENERATED_BODY()

public:
    UGameFlowPositionSaveParticipant();

    // BlueprintNativeEvent overrides. The _Implementation suffix is Unreal's (Doc02 20.5).
    virtual bool getSnapshotForSave_Implementation(FInstancedStruct& snapshot) const override;
    virtual bool restoreFromSnapshot_Implementation(const FInstancedStruct& snapshot, int32 savedVersion) override;

    /** True when the file had a position for this player (a new character has none). */
    bool getRestoredPosition(FVector& location, float& yaw) const;
    void clearRestoredPosition();

private:
    bool hasRestoredPosition = false;
    FVector restoredLocation = FVector::ZeroVector;
    float restoredYaw = 0.0f;
};
