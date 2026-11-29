// Private/BuildingFramework/Tests/BuildingTestWorld.cpp
#include "BuildingFramework/Tests/BuildingTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/BuildingSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "CraftingFramework/03Interfaces/BPI_ProgressionQuery.h"
#include "CraftingFramework/Stubs/CraftingStubs.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestCharacter.h"
#include "ItemInventoryFramework/Stubs/AInventoryTestPlayerState.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "PhysicsEngine/BodyInstance.h"

FBuildingTestWorld::FBuildingTestWorld(){
    UWorld* world = fixture.world();
    building = world->GetSubsystem<UBuildingSubsystem>();
    catalog = UBuildingCatalogSubsystem::get(world);
    catalog->resetForTest();
    progression = NewObject<UStubProgressionQuery>(fixture.services());
    fixture.services()->registerSeam(UBPI_ProgressionQuery::StaticClass(), progression);
    // The floor: level geometry tagged as ground (3.2 "terrain or rock", BD36). Movable mobility, because a registered
    // Static mesh component refuses SetStaticMesh; the BlockAll profile keeps its object type WorldStatic, which is what
    // probeGround queries.
    const FTransform floorTransform(FRotator::ZeroRotator, FVector(0.0f, 0.0f, -50.0f), FVector(100.0f, 100.0f, 1.0f));
    AStaticMeshActor* floor = world->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), floorTransform);
    UStaticMeshComponent* floorMesh = floor->GetStaticMeshComponent();
    floorMesh->SetMobility(EComponentMobility::Movable);
    floorMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    floorMesh->SetCollisionProfileName(TEXT("BlockAll"));
    floor->Tags.Add(TEXT("BuildingGround"));   // BD36: only tagged meshes (or landscape) are ground
    // The fixture world never steps physics; push the new body into the scene-query structure now.
    if(FPhysScene* scene = world->GetPhysicsScene()){
        if(FBodyInstance* body = floorMesh->GetBodyInstance()){
            if(body->GetPhysicsActor() != nullptr){
                scene->UpdateActorInAccelerationStructure(body->GetPhysicsActor());
            }
        }
        scene->Flush();
    }
}

UDA_BuildingPieceDefinition* FBuildingTestWorld::addPiece(FName pieceId, bool isGround, const FVector& halfSize, float falloff, float threshold, const TArray<FS_BuildMaterialCost>& cost){
    UDA_BuildingPieceDefinition* piece = NewObject<UDA_BuildingPieceDefinition>(catalog);
    piece->pieceId = pieceId;
    piece->attachmentMethod = isGround ? E_AttachmentMethod::Ground : E_AttachmentMethod::FreeformSurface;
    piece->supportBounds = FBox(FVector(-halfSize.X, -halfSize.Y, 0.0f), FVector(halfSize.X, halfSize.Y, halfSize.Z * 2.0f));   // origin at the bottom
    piece->autoSupportBounds = false;
    piece->integrityFalloffPerHop = falloff;
    piece->collapseThreshold = threshold;
    piece->strainedThreshold = threshold + 20.0f;
    piece->materialCost = cost;
    catalog->registerPiece(piece);
    return piece;
}

AInventoryTestPlayerState* FBuildingTestWorld::makeBuilder(const FVector& location){
    AInventoryTestPlayerState* player = fixture.makePlayer();
    AInventoryTestCharacter* character = fixture.makeCharacterFor(player);
    character->SetActorLocation(location);
    return player;
}

FGuid FBuildingTestWorld::place(AInventoryTestPlayerState* player, FName pieceId, const FVector& location, float yaw){
    FS_BuildPlacementRequest request;
    request.definitionId = pieceId;
    request.proposedTransform = FTransform(FRotator(0.0f, yaw, 0.0f), location);
    FS_BuildCheckOptions options;
    options.skipPlayerChecks = true;
    FGuid newId;
    building->requestPlacePiece(player, request, newId, options);
    return newId;
}

#endif
