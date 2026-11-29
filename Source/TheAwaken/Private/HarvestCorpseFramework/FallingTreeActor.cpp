#include "HarvestCorpseFramework/FallingTreeActor.h"
#include "HarvestCorpseFramework/DA_TreeType.h"
#include "HarvestCorpseFramework/HarvestLog.h"
#include "HarvestCorpseFramework/HarvestServices.h"
#include "HarvestCorpseFramework/UHarvestSettings.h"
#include "ItemInventoryFramework/InventoryServices.h"
#include "ItemInventoryFramework/UItemCatalogSubsystem.h"
#include "ItemInventoryFramework/UDA_ItemDefinition.h"
#include "CosmeticEventsEnvironmentPresentationFramework/CosmeticEventSubsystem.h"
#include "CosmeticEventsEnvironmentPresentationFramework/02Tags/T_CosmeticEventsEnvironmentPresentationFramework.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AFallingTreeActor::AFallingTreeActor(){
    PrimaryActorTick.bCanEverTick = false;
    bReplicates = true;
    SetReplicateMovement(true);
    SetNetUpdateFrequency(UHarvestSettings::get()->fallingTreeNetUpdateFrequency);

    trunk = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Trunk"));
    SetRootComponent(trunk);
    trunk->SetMobility(EComponentMobility::Movable);
    trunk->SetCollisionProfileName(TEXT("PhysicsActor"));
}

void AFallingTreeActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME_CONDITION(AFallingTreeActor, meshAsset, COND_InitialOnly);
}

void AFallingTreeActor::initializeFall(const UDA_TreeType* type, UStaticMesh* mesh, const FVector& pushDirection, APlayerState* chopperPlayer){
    treeType = type;
    meshAsset = mesh;
    push = pushDirection;
    chopper = chopperPlayer;
    trunk->SetStaticMesh(meshAsset);
}

void AFallingTreeActor::OnRep_meshAsset(){
    trunk->SetStaticMesh(meshAsset);
}

void AFallingTreeActor::BeginPlay(){
    Super::BeginPlay();
    trunk->SetStaticMesh(meshAsset);
    if(!HasAuthority()){
        // Clients: nothing to start. The engine's physics replication (bRepPhysics in the replicated movement) turns simulation on
        // here and pulls the trunk toward the host's (Doc02 19.7).
        return;
    }
    trunk->SetSimulatePhysics(true);
    // Tip it: a push at the top, away from the chopper. VelChange-like: scaled by the mass so every tree size falls alike.
    const FBox bounds = trunk->Bounds.GetBox();
    const FVector top = FVector(bounds.GetCenter().X, bounds.GetCenter().Y, bounds.Max.Z);
    trunk->AddImpulseAtLocation(push * UHarvestSettings::get()->fallPushSpeed * trunk->GetMass(), top);
    if(UWorld* world = GetWorld()){
        fallStartSeconds = world->GetTimeSeconds();
        world->GetTimerManager().SetTimer(restTimer, this, &AFallingTreeActor::checkRest, 0.5f, true);
    }
}

void AFallingTreeActor::checkRest(){
    const UWorld* world = GetWorld();
    if(world == nullptr){
        return;
    }
    const double elapsed = world->GetTimeSeconds() - fallStartSeconds;
    const bool resting = elapsed > 1.0 && !trunk->IsAnyRigidBodyAwake();
    if(resting || elapsed > UHarvestSettings::get()->maxFallSeconds){
        breakIntoPieces();
    }
}

void AFallingTreeActor::breakIntoPieces(){
    if(UWorld* world = GetWorld()){
        world->GetTimerManager().ClearTimer(restTimer);
    }
    const UItemCatalogSubsystem* catalog = UItemCatalogSubsystem::get(this);
    const UDA_ItemDefinition* piece = (catalog != nullptr && treeType != nullptr) ? catalog->getDefinition(treeType->pieceItemId) : nullptr;
    const UInventoryServices* services = UInventoryServices::get(this);
    // 3.5: the count depends on the tree's height. The trunk carries the placed tree's scale (fell() spawns it with it).
    const int32 count = treeType != nullptr ? FMath::Max(1, FMath::RoundToInt32(treeType->pieceCount * GetActorScale3D().Z)) : 0;
    // The trunk's long axis is its local up: lay the pieces along it, from the foot to the crown.
    const FVector axis = GetActorUpVector();
    const float halfLength = trunk->Bounds.BoxExtent.Size();
    const FVector centre = trunk->Bounds.Origin;
    if(piece != nullptr && services != nullptr){
        for(int32 index = 0; index < count; index++){
            const float alpha = (static_cast<float>(index) + 0.5f) / static_cast<float>(count) - 0.5f;
            const FVector location = centre + axis * (alpha * halfLength) + FVector(0.0f, 0.0f, 20.0f);
            // A103 S4-F01: a heavy cut yield is loose from the start; a player picks it up into the hands (B07).
            services->spawnLooseItem(chopper.Get(), UHarvestServices::makeLooseEntry(this, *piece, 1), location);
        }
    }else{
        HARVEST_LOG(Error, this, "felled trunk: no piece item %s in the catalog, nothing dropped", treeType != nullptr ? *treeType->pieceItemId.ToString() : TEXT("(no type)"));
    }
    if(UCosmeticEventSubsystem* cosmetics = UCosmeticEventSubsystem::get(this)){
        FS_CosmeticEvent event;
        event.eventTag = T_Cosmetic_Event_World_Break;   // A89
        event.location = centre;
        event.magnitude = static_cast<float>(count);
        cosmetics->raiseCosmeticEvent(event);
    }
    HARVEST_LOG(Log, this, "felled trunk broke into %d x %s at %s", count, treeType != nullptr ? *treeType->pieceItemId.ToString() : TEXT("-"), *centre.ToString());
    Destroy();
}
