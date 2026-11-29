#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CheckpointRespawnFramework/01Structs/S_CheckpointRespawnFramework.h"
#include "BFL_CheckpointValidation.generated.h"

UCLASS()
class THEAWAKEN_API UBFL_CheckpointValidation : public UBlueprintFunctionLibrary{
    GENERATED_BODY()

public:
    // Pure, for tests: the rules of 3.4 / 4.2 on a set of records. dungeonIds = the ids in DT_DungeonDefinition.
    static void validateRecords(const TArray<FS_CheckpointRecord>& records, const TSet<FName>& dungeonIds, TArray<FString>& outErrors, TArray<FString>& outWarnings);
    // Everything for the running world: the rules asset, the dungeon table, the records the subsystem holds.
    static int32 validateWorld(const UObject* worldContext, TArray<FString>& outErrors);
};
