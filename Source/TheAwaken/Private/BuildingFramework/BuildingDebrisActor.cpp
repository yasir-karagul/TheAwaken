#include "BuildingFramework/BuildingDebrisActor.h"
#include "BuildingFramework/BuildingCatalogSubsystem.h"
#include "BuildingFramework/DA_BuildingPieceDefinition.h"
#include "BuildingFramework/UBuildingSettings.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Net/UnrealNetwork.h"

ABuildingDebrisActor::ABuildingDebrisActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    SetReplicatingMovement(false);   // B01-05: not replicated body by body
    mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    SetRootComponent(mesh);
    mesh->SetMobility(EComponentMobility::Movable);
}

void ABuildingDebrisActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(ABuildingDebrisActor, definitionId, COND_InitialOnly);
    DOREPLIFETIME_CONDITION(ABuildingDebrisActor, startImpulse, COND_InitialOnly);
}

void ABuildingDebrisActor::setup(FName pieceDefinitionId, const FVector& impulse){
    definitionId = pieceDefinitionId;
    startImpulse = impulse;
}

void ABuildingDebrisActor::BeginPlay(){
    Super::BeginPlay();
    const UBuildingCatalogSubsystem* catalog = UBuildingCatalogSubsystem::get(this);
    const UDA_BuildingPieceDefinition* definition = catalog != nullptr ? catalog->getPiece(definitionId) : nullptr;
    if(definition != nullptr){
        mesh->SetStaticMesh(definition->mesh.LoadSynchronous());
    }
    const UBuildingSettings* settings = UBuildingSettings::get();
    // 10.3: the placed-state collision is gone and physics takes over: organic, not a canned animation.
    // Tip: make a collision profile "BuildingDebris" that ignores Pawn and set it in the settings, so debris never shoves players.
    mesh->SetCollisionProfileName(settings->collapseCollisionProfile);
    mesh->SetSimulatePhysics(true);
    mesh->AddImpulse(FVector(startImpulse), NAME_None, true);
    if(HasAuthority()){
        SetLifeSpan(settings->debrisLifetimeSeconds);   // Doc02 19.7: a lifetime held in data, no global cap (A102 ST-03)
    }
}
