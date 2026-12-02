#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "BuildingFramework/Tests/BuildingTestWorld.h"

class AInventoryTestPlayerState;
class UDA_ProcessingRecipe;
class UInventoryData;
class UProcessingComponent;
class UProcessingSubsystem;

// B01's test world (R01 fixture, a 100 m floor, an empty building catalog) plus Processing: test recipes, stations placed
// through B01's real placement, and a frozen clock (B01's testGameTime) that the test moves.
struct FProcessingTestWorld{
    FProcessingTestWorld();

    FBuildingTestWorld build;
    UProcessingSubsystem* processing = nullptr;
    AInventoryTestPlayerState* player = nullptr;
    int64 clock = 100000;
    int32 pieceCount = 0;

    UDA_ProcessingRecipe* addProcessingRecipe(FName recipeId, FName inputItemId, FName outputItemId, int32 outputQuantity, int32 durationSeconds, const FGameplayTag& stationTag);
    // A plain station piece (AProcessingStationPieceActor) carrying that tag.
    UProcessingComponent* makeStation(const FGameplayTag& stationTag, FGuid* outPieceId = nullptr, int32 outputCapacity = 10, int32 inputCapacity = 10);
    // A fueled campfire (B01 light piece, 1200 s of fuel), lit at the current clock.
    UProcessingComponent* makeCampfire(FGuid& outPieceId);
    UInventoryData* bag() const;
    // Moves the frozen clock and advances every timed station to it.
    void setClock(int64 time);
};
