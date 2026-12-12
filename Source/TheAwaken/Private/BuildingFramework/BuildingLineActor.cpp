#include "BuildingFramework/BuildingLineActor.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "GameFrameworkClassTable/AwakenNetWake.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"

ABuildingLineActor::ABuildingLineActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    SetReplicatingMovement(false);
    cable = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cable"));
    SetRootComponent(cable);
    // Focusable by Doc B18's trace (DA_InteractionSettings::interactionChannel, ECC_GameTraceChannel1 by default) for B09's
    // ride interaction; it blocks nobody and no line of sight.
    cable->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    cable->SetCollisionResponseToAllChannels(ECR_Ignore);
    cable->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Overlap);   // B18: "interactables must OVERLAP it"
}

void ABuildingLineActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ABuildingLineActor, lineId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABuildingLineActor, definitionId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABuildingLineActor, pointA, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABuildingLineActor, pointB, COND_InitialOnly);
}

void ABuildingLineActor::applyRecord(const FS_LineRecord& record){
    lineId = record.lineId;
    definitionId = record.definitionId;
    pointA = record.pointA;
    pointB = record.pointB;
}

void ABuildingLineActor::BeginPlay(){
    Super::BeginPlay();
    layoutCable();
    AwakenNet::goDormantSoon(this, UBuildingSettings::get()->pieceCullDistanceCm);   // FIX-4 / OPT-TRN-001: lines never slept before
}

void ABuildingLineActor::layoutCable(){
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UDA_BuildingPieceDefinition* definition = catalog != nullptr ? catalog->getPiece(definitionId) : nullptr;
    if(definition == nullptr){
        return;
    }
    UStaticMesh* mesh = definition->mesh.LoadSynchronous();
    cable->SetStaticMesh(mesh);
    // A mesh modelled along +X, one unit long per its bounds, is stretched from A to B.
    const FVector span = FVector(pointB) - FVector(pointA);
    const float meshLength = mesh != nullptr ? FMath::Max(1.0f, static_cast<float>(mesh->GetBoundingBox().GetSize().X)) : 100.0f;
    SetActorLocationAndRotation((FVector(pointA) + FVector(pointB)) * 0.5f, span.Rotation());
    SetActorScale3D(FVector(span.Size() / meshLength, 1.0f, 1.0f));
}

FGuid ABuildingLineActor::getLineId() const{
    return lineId;
}

FName ABuildingLineActor::getDefinitionId() const{
    return definitionId;
}

FVector ABuildingLineActor::getPointA() const{
    return pointA;
}

FVector ABuildingLineActor::getPointB() const{
    return pointB;
}
