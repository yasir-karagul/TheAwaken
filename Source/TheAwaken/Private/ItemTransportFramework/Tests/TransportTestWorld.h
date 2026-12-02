#pragma once

#include "CoreMinimal.h"
#include "BuildingFramework/Tests/BuildingTestWorld.h"

class APawn;
class AInventoryTestPlayerState;
class UDA_TransportLinkDefinition;
class UInventoryData;
class UStubRideMovement;
class UTransportSubsystem;

// B01's test world (R01 fixture, a 100 m static floor, an empty building catalog) plus Transport: test line types,
// the stub mover and a frozen clock. Lines are placed through B01's real placement, with the player checks skipped.
struct FTransportTestWorld{
    FTransportTestWorld();

    FBuildingTestWorld build;
    UTransportSubsystem* transport = nullptr;
    UStubRideMovement* mover = nullptr;
    AInventoryTestPlayerState* builder = nullptr;
    double clock = 1000.0;
    int32 lineCount = 0;

    // A line type: a B01 TwoPoint piece and its transport definition, both called lineTypeId.
    UDA_TransportLinkDefinition* addLineType(FName lineTypeId, float travelSpeed, int32 capacity, bool isAdvanced, int32 maxPackets = 4, float maxDistance = 6000.0f);
    // Two posts standing on the floor, `distance` apart along X, tops at topA / topB (cm), and a line between the tops.
    FGuid makeLine(FName lineTypeId, float distance, float topA, float topB, FGuid* outEndA = nullptr, FGuid* outEndB = nullptr);
    // TD8: a container inventory whose id is that end piece's id.
    UInventoryData* addStorage(const FGuid& endPieceId, int32 perTypeLimit = 50);
    AInventoryTestPlayerState* makePlayerAt(const FVector& location);
    APawn* pawnOf(AInventoryTestPlayerState* player) const;
    FVector pointOn(const FGuid& lineId, float fraction) const;
    // Moves the frozen clock forward and runs everything due.
    void advance(double seconds);
};
