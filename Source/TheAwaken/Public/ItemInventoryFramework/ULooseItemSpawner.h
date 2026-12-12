#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "ItemInventoryFramework/03Interfaces/BPI_LooseItemSpawner.h"
#include "ULooseItemSpawner.generated.h"

// The real implementation of the loose-item seam: spawns an ALooseItemActor.
UCLASS()
class THEAWAKEN_API ULooseItemSpawner : public UObject, public IBPI_LooseItemSpawner{
    GENERATED_BODY()

public:
    virtual AActor* spawnLooseItem_Implementation(APlayerState* instigatorPlayer, const FS_InventoryEntry& entry, FVector location) override;

private:
    // OPT-INV-002 / FIX-12: units dropped at the same point in the same frame are spread on a small disc, so their bodies do not overlap,
    // keep pushing each other and never sleep (measured: 200 at one spot stayed awake for 40 s).
    uint64 spreadFrame = 0;
    FVector spreadOrigin = FVector::ZeroVector;
    int32 spreadIndex = 0;
};
