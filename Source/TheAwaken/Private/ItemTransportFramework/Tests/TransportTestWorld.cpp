#include "ItemTransportFramework/Tests/TransportTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "ItemInventoryFramework/UInventoryData.h"
#include "ItemInventoryFramework/UInventoryRegistrySubsystem.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestCharacter.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "ItemTransportFramework/DA_TransportLinkDefinition.h"
#include "ItemTransportFramework/TransportLinkActor.h"
#include "ItemTransportFramework/TransportSubsystem.h"
#include "ItemTransportFramework/03Interfaces/BPI_RideMovement.h"
#include "ItemTransportFramework/Stubs/TransportStubs.h"

FTransportTestWorld::FTransportTestWorld(){
    transport = UTransportSubsystem::get(build.fixture.world());
    transport->resetDefinitionsForTest();
    transport->setTestNow(clock);
    // Replaces the TEMPORARY default mover registered by the subsystem: tests never move a character.
    mover = NewObject<UStubRideMovement>(build.fixture.services());
    build.fixture.services()->registerSeam(UBPI_RideMovement::StaticClass(), mover);
    builder = build.makeBuilder(FVector(0.0f, 4800.0f, 100.0f));   // far from every line: never in a sweep
}

UDA_TransportLinkDefinition* FTransportTestWorld::addLineType(FName lineTypeId, float travelSpeed, int32 capacity, bool isAdvanced, int32 maxPackets, float maxDistance){
    UDA_BuildingPieceDefinition* piece = build.addPiece(lineTypeId, false, FVector(5.0f), 1.0f, 0.0f, {});
    piece->placementMode = E_BuildPlacementMode::TwoPoint;
    piece->maxLineDistance = maxDistance;
    piece->lineActorClass = TSoftClassPtr<ABuildingLineActor>(ATransportLinkActor::StaticClass());
    UDA_TransportLinkDefinition* definition = NewObject<UDA_TransportLinkDefinition>(transport);
    definition->lineDefinitionId = lineTypeId;
    definition->travelSpeed = travelSpeed;
    definition->capacity = capacity;
    definition->runsBothWays = isAdvanced;
    definition->maxPacketsInTransit = maxPackets;
    definition->maxDistance = maxDistance;
    transport->registerDefinition(definition);
    return definition;
}

FGuid FTransportTestWorld::makeLine(FName lineTypeId, float distance, float topA, float topB, FGuid* outEndA, FGuid* outEndB){
    // Each line on its own row of the 100 m floor (y from -40 m, 8 m apart), so no line ever blocks another's sweep.
    const float y = -4000.0f + lineCount * 800.0f;
    const float x = -2500.0f;
    const FName postA(*FString::Printf(TEXT("TestPostA%d"), lineCount));
    const FName postB(*FString::Printf(TEXT("TestPostB%d"), lineCount));
    lineCount++;
    build.addPiece(postA, true, FVector(20.0f, 20.0f, topA * 0.5f), 1.0f, 0.0f, {});
    build.addPiece(postB, true, FVector(20.0f, 20.0f, topB * 0.5f), 1.0f, 0.0f, {});
    const FGuid endA = build.place(builder, postA, FVector(x, y, 0.0f));
    const FGuid endB = build.place(builder, postB, FVector(x + distance, y, 0.0f));
    if(outEndA != nullptr){
        *outEndA = endA;
    }
    if(outEndB != nullptr){
        *outEndB = endB;
    }
    FS_BuildPlacementRequest request;
    request.definitionId = lineTypeId;
    request.proposedTransform = FTransform(FVector(x, y, topA));
    request.hasSecondTransform = true;
    request.secondTransform = FTransform(FVector(x + distance, y, topB));
    FS_BuildCheckOptions options;
    options.skipPlayerChecks = true;
    options.skipCost = true;
    options.skipUnlock = true;
    FGuid lineId;
    build.building->requestPlacePiece(builder, request, lineId, options);
    return lineId;
}

UInventoryData* FTransportTestWorld::addStorage(const FGuid& endPieceId, int32 perTypeLimit){
    FS_ContainerRules rules;
    rules.defaultPerTypeLimit = perTypeLimit;
    return build.fixture.registry()->findOrCreateInventory(E_InventoryType::Container, endPieceId, rules);
}

AInventoryTestPlayerState* FTransportTestWorld::makePlayerAt(const FVector& location){
    return build.makeBuilder(location);
}

APawn* FTransportTestWorld::pawnOf(AInventoryTestPlayerState* player) const{
    return player != nullptr ? player->GetPawn() : nullptr;
}

FVector FTransportTestWorld::pointOn(const FGuid& lineId, float fraction) const{
    FS_TransportLineShape shape;
    transport->describeLine(lineId, shape);
    return FTransportMath::pointAt(shape.pointA, shape.pointB, fraction);
}

void FTransportTestWorld::advance(double seconds){
    clock += seconds;
    transport->setTestNow(clock);
    transport->processDue();
}

#endif
