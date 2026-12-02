// Public/SpawnFramework/USpawnSettings.h
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "USpawnSettings.generated.h"

class ABaseAICharacter;
class UDA_FriendlyNPCRoster;
class UDA_SpawnPointIndex;
class UDataTable;

// Project Settings -> Game -> Awaken Spawn (Doc R14 3.13, 3.14, §11; guide Step 3). No number is chosen by the documents: every default is a
// grey-box placeholder.
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Awaken Spawn"))
class THEAWAKEN_API USpawnSettings : public UDeveloperSettings{
    GENERATED_BODY()

public:
    USpawnSettings();

    static const USpawnSettings* get(){
        return GetDefault<USpawnSettings>();
    }

    UPROPERTY(Config, EditAnywhere, Category = "Creation", meta = (ClampMin = "1")) int32 maxCreationsPerFrame = 2;            // 3.14
    UPROPERTY(Config, EditAnywhere, Category = "Creation", meta = (ClampMin = "1")) int32 globalCap = 40;                      // 3.14, ambient only
    UPROPERTY(Config, EditAnywhere, Category = "Creation") TSoftObjectPtr<UDataTable> playerCountScaling;                      // DT_PlayerCountScaling (3.8)
    UPROPERTY(Config, EditAnywhere, Category = "Creation") TSoftClassPtr<ABaseAICharacter> defaultAIClass;                    // problem 39

    UPROPERTY(Config, EditAnywhere, Category = "Distances", meta = (ClampMin = "0")) float minPlayerDistanceCm = 3000.0f;       // 3.13
    UPROPERTY(Config, EditAnywhere, Category = "Distances", meta = (ClampMin = "0")) float guardMinDistanceCm = 300.0f;         // 3.3
    UPROPERTY(Config, EditAnywhere, Category = "Distances", meta = (ClampMin = "0")) float guardMaxDistanceCm = 1000.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Distances", meta = (ClampMin = "0")) float guardRingRadiusCm = 1000.0f;         // S5-F03
    UPROPERTY(Config, EditAnywhere, Category = "Distances", meta = (ClampMin = "0")) float guardRelaxedRadiusCm = 3000.0f;
    UPROPERTY(Config, EditAnywhere, Category = "Distances", meta = (ClampMin = "0")) float regarrisonClearDistanceCm = 8000.0f;  // 3.5, A87
    UPROPERTY(Config, EditAnywhere, Category = "Distances", meta = (ClampMin = "0")) float ambientDespawnRadiusCm = 15000.0f;    // 3.8
    UPROPERTY(Config, EditAnywhere, Category = "Distances", meta = (ClampMin = "0")) float npcSlotSpacingCm = 150.0f;            // 3.13, S5-F22
    UPROPERTY(Config, EditAnywhere, Category = "Distances", meta = (ClampMin = "0")) float residentRingRadiusCm = 150.0f;        // Step 10

    UPROPERTY(Config, EditAnywhere, Category = "Timers", meta = (ClampMin = "1")) float ambientDistanceCheckSeconds = 10.0f;     // problem 31
    UPROPERTY(Config, EditAnywhere, Category = "Timers", meta = (ClampMin = "1")) float pendingCheckSeconds = 5.0f;             // problems 16, 27

    // One baked asset per map (Awaken.Spawn.BuildNPCRoster), picked by mapName like B12's zone lists.
    UPROPERTY(Config, EditAnywhere, Category = "Baked") TArray<TSoftObjectPtr<UDA_FriendlyNPCRoster>> friendlyRosters;
    UPROPERTY(Config, EditAnywhere, Category = "Baked") TArray<TSoftObjectPtr<UDA_SpawnPointIndex>> spawnPointIndexes;
    UPROPERTY(Config, EditAnywhere, Category = "Baked") FString bakeFolder = TEXT("/Game/Awaken/Spawn/Baked");
};
