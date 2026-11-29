#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "UCheckpointSettings.generated.h"

class UDA_CheckpointRules;
class UDA_CheckpointList;
class UDataTable;

// Project Settings -> Game -> Awaken Checkpoint. Only pointers: every number is on UDA_CheckpointRules (CD21).
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Checkpoint"))
class THEAWAKEN_API UCheckpointSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    UCheckpointSettings();

    static const UCheckpointSettings* get(){
        return GetDefault<UCheckpointSettings>();
    }

    UPROPERTY(Config, EditAnywhere, Category = "Data") TSoftObjectPtr<UDA_CheckpointRules> rules;
    // DT_DungeonDefinition (4.2, CD7). Row struct FS_DungeonDefinitionRow.
    UPROPERTY(Config, EditAnywhere, Category = "Data") TSoftObjectPtr<UDataTable> dungeonTable;
    // One list per map (CD6). The subsystem picks the one whose map matches the running world.
    UPROPERTY(Config, EditAnywhere, Category = "Data") TArray<TSoftObjectPtr<UDA_CheckpointList>> checkpointLists;
};
