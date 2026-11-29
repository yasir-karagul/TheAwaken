#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "CheckpointRespawnFramework/01Structs/S_CheckpointRespawnFramework.h"
#include "BPI_AwayDeathResolver.generated.h"

UINTERFACE(BlueprintType)
class UBPI_AwayDeathResolver : public UInterface{
    GENERATED_BODY()
};

// CD16: Doc B20 answers this. A Downed pawn of a player who left keeps bleeding out (3.5); its outcome is stored with the
// player's held state, and B20 hands it back through UCheckpointSubsystem::resolveReturnedPlayer when the player returns.
class THEAWAKEN_API IBPI_AwayDeathResolver{
    GENERATED_BODY()

public:
    // Command, host. The outcome of the kept pawn (bled out, or revived). B20 stores it with the held state.
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable) void storeAwayOutcome(const FS_PendingAwayDeath& outcome);
    // Command, host. S2-F07: "DetachBag runs on the held inventory". B20 moves the held bag, worn gear and hotbar snapshot into a
    // bag record at `location` (through UDeathBagSubsystem::createBag / setBagContents) and marks the held state Bagless.
    // False when it could not (the bag then stays with the held state and is detached on the return).
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable) bool detachHeldBag(const FString& playerIdentity, FVector location);
};
