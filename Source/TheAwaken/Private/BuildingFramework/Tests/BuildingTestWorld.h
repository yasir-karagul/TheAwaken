// Private/BuildingFramework/Tests/BuildingTestWorld.h
#pragma once

#include "CoreMinimal.h"
#include "BuildingFramework/01Structs/S_BuildingFramework.h"
#include "ItemInventoryFramework/Tests/InventoryTestFixture.h"

class UBuildingSubsystem;
class UBuildingCatalogSubsystem;
class UDA_BuildingPieceDefinition;
class UStubProgressionQuery;
class AInventoryTestPlayerState;

// R01's fixture world, plus a flat static floor (top at z = 0, 100 m across), an empty building catalog, and the
// progression stub (nothing unlocked unless a test unlocks it).
struct FBuildingTestWorld{
    FBuildingTestWorld();

    FInventoryTestFixture fixture;
    UBuildingSubsystem* building = nullptr;
    UBuildingCatalogSubsystem* catalog = nullptr;
    UStubProgressionQuery* progression = nullptr;

    // A box piece with this half size (cm). falloff and threshold as in 3.2.
    UDA_BuildingPieceDefinition* addPiece(FName pieceId, bool isGround, const FVector& halfSize, float falloff, float threshold, const TArray<FS_BuildMaterialCost>& cost);
    // A player with a bag (and a stub character standing at `location`).
    AInventoryTestPlayerState* makeBuilder(const FVector& location);
    // Places with skipPlayerChecks (the eye and line of sight are tested in PIE, BU14.8). Returns the id, or invalid.
    FGuid place(AInventoryTestPlayerState* player, FName pieceId, const FVector& location, float yaw = 0.0f);
};
