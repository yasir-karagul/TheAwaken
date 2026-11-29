#include "ProcessingFramework/Tests/ProcessingTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingFramework/BuildingPieceActor.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UPlayerInventoryComponent.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "ProcessingFramework/DA_ProcessingRecipe.h"
#include "ProcessingFramework/ProcessingComponent.h"
#include "ProcessingFramework/ProcessingStationPieceActor.h"
#include "ProcessingFramework/ProcessingSubsystem.h"
#include "ProcessingFramework/Stubs/ProcessingTestActors.h"

FProcessingTestWorld::FProcessingTestWorld(){
    processing = UProcessingSubsystem::get(build.fixture.world());
    processing->resetRecipesForTest();
    processing->testDay = 0;
    build.building->testGameTime = clock;
    player = build.makeBuilder(FVector(0.0f, 0.0f, 100.0f));
}

UDA_ProcessingRecipe* FProcessingTestWorld::addProcessingRecipe(FName recipeId, FName inputItemId, FName outputItemId, int32 outputQuantity, int32 durationSeconds, const FGameplayTag& stationTag){
    UDA_ProcessingRecipe* recipe = NewObject<UDA_ProcessingRecipe>(processing);
    recipe->recipeId = recipeId;
    recipe->inputItemId = inputItemId;
    recipe->outputItemId = outputItemId;
    recipe->outputQuantity = outputQuantity;
    recipe->durationSeconds = durationSeconds;
    recipe->requiredStationTag = stationTag;
    processing->registerRecipe(recipe);
    return recipe;
}

UProcessingComponent* FProcessingTestWorld::makeStation(const FGameplayTag& stationTag, FGuid* outPieceId, int32 outputCapacity, int32 inputCapacity){
    const FName pieceId(*FString::Printf(TEXT("TestStation%d"), pieceCount));
    UDA_BuildingPieceDefinition* definition = build.addPiece(pieceId, true, FVector(50.0f), 1.0f, 0.0f, {});
    definition->pieceActorClass = TSoftClassPtr<ABuildingPieceActor>(AProcessingStationPieceActor::StaticClass());
    const FGuid placed = build.place(player, pieceId, FVector(300.0f * (pieceCount + 1), 0.0f, 0.0f));
    pieceCount++;
    if(outPieceId != nullptr){
        *outPieceId = placed;
    }
    UProcessingComponent* station = UProcessingComponent::findOn(build.building->findPieceActor(placed));
    if(station != nullptr){
        station->stationTags.AddTag(stationTag);
        station->outputCapacity = outputCapacity;
        station->inputCapacity = inputCapacity;
    }
    return station;
}

UProcessingComponent* FProcessingTestWorld::makeCampfire(FGuid& outPieceId){
    const FName pieceId(*FString::Printf(TEXT("TestCampfire%d"), pieceCount));
    UDA_BuildingPieceDefinition* definition = build.addPiece(pieceId, true, FVector(50.0f), 1.0f, 0.0f, {});
    definition->pieceActorClass = TSoftClassPtr<ABuildingPieceActor>(AProcessingTestCampfire::StaticClass());
    definition->emitsLight = true;
    definition->requiresFuel = true;
    definition->fuelBurnDuration = 3600.0f;
    definition->fuelSecondsPerItem = 1200.0f;
    outPieceId = build.place(player, pieceId, FVector(300.0f * (pieceCount + 1), 0.0f, 0.0f));
    pieceCount++;
    FS_BuildCheckOptions options;
    options.skipPlayerChecks = true;
    options.skipCost = true;
    build.building->refuelLight(player, outPieceId, options);           // 1200 s of fuel (B01 BU10)
    build.building->setLightLit(player, outPieceId, true, options);     // lit at the current clock
    return UProcessingComponent::findOn(build.building->findPieceActor(outPieceId));
}

UInventoryData* FProcessingTestWorld::bag() const{
    const UPlayerInventoryComponent* inventory = UPlayerInventoryComponent::findFor(player);
    return inventory != nullptr ? inventory->getPersonalInventory() : nullptr;
}

void FProcessingTestWorld::setClock(int64 time){
    clock = time;
    build.building->testGameTime = time;
    processing->processDueAt(time);
}

#endif
