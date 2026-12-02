// Public/SpawnFramework/DA_SpawnPointIndex.h
// PROPOSED (guide, problem 15). Every ASpawnPoint of one map, loaded or not, baked with the roster. Posts of an unloaded zone come from here.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SpawnFramework/01Structs/S_SpawnFramework.h"
#include "DA_SpawnPointIndex.generated.h"

UCLASS(BlueprintType)
class THEAWAKEN_API UDA_SpawnPointIndex : public UDataAsset{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Index") FName mapName;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Index") TArray<FS_SpawnPointIndexRow> rows;

    const FS_SpawnPointIndexRow* findRow(const FGuid& spawnPointId) const;
};
