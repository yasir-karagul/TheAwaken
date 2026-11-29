#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthSpotQuery.h"
#include "HarvestCorpseFramework/03Interfaces/BPI_TreeRegrowthLineSink.h"
#include "HarvestStubs.generated.h"

// TEMPORARY STUB — owner Doc B01. A world overlap of the box against pawns and world-dynamic objects (characters, containers,
// placed pieces). Loose bodies (physics objects: logs, corpses) do not block: B08 3.5 lists pieces, build sites, containers and
// characters only. Ignores the tree's own stump and the static landscape. Unloaded area: nothing to overlap, so free.
UCLASS()
class THEAWAKEN_API UStubTreeRegrowthSpotQuery : public UObject, public IBPI_TreeRegrowthSpotQuery{
    GENERATED_BODY()

public:
    virtual bool isRegrowthSpotBlocked_Implementation(UObject* worldContext, const FBox& box, FString& blockerName) override;

    // Tests: force an answer without building a world. -1 = do the overlap, 0 = free, 1 = blocked.
    int32 forcedAnswer = -1;
    int32 callCount = 0;
};

// TEMPORARY STUB — owner Doc B09. Counts the calls; removes nothing (there are no lines before B09 exists).
UCLASS()
class THEAWAKEN_API UStubTreeRegrowthLineSink : public UObject, public IBPI_TreeRegrowthLineSink{
    GENERATED_BODY()

public:
    virtual int32 destroyLinesTouchingBox_Implementation(UObject* worldContext, const FBox& box) override;

    int32 callCount = 0;
    FBox lastBox = FBox(ForceInit);
};
